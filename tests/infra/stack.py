"""The docker compose project of the test server: its files under tests/.run/, build, start and stop."""
import hashlib
import json
import os
import re
import shutil
import subprocess
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SERVER_DIR = REPO / "server"
RUN_DIR = REPO / "tests" / ".run"
MODULE_CONF = SERVER_DIR / "modules" / "mod-land-plots" / "conf" / "mod_land_plots.conf.dist"

IMAGE_TAG = "nova-test"    # never the images of the user's own server
CLIENT_DATA_VOLUME = "server_ac-client-data"
DB_PASSWORD = "password"
DEFAULT_PORTS = {"db": 3316, "auth": 3734, "world": 8095, "soap": 7888}

WORLD_CONF = {
    "SOAP.Enabled": "1",
    "SOAP.IP": '"0.0.0.0"',
    "ChatLog.Enable": "1",
    "Appender.UiBridge": "2,4,0,ui-bridge.log,w",    # where the client's test addon answers
    "Logger.chat.addon.whisper": "4,UiBridge",
    "ChatFlood.MessageCount": "0",
    "ChatFlood.AddonMessageCount": "0",
    "ChatFlood.MuteTime": "0",
    "SkipCinematics": "2",
    "Warden.Enabled": "0",    # the headless client cannot answer it
}
MODULE_OPTIONS = {
    "LandPlots.Enable": "1",
    "LandPlots.Announce": "1",
    "LandPlots.Price.Default": "1000000",
    "LandPlots.ObjectLimit": "50",
}


class StackError(Exception):
    pass


def set_options(text, options):
    """A .conf.dist with options replaced, or appended if it does not have them."""
    for key, value in options.items():
        line = f"{key} = {value}"
        text, found = re.subn(rf"(?m)^{re.escape(key)}\s*=.*$", lambda _: line, text)
        if not found:
            text += f"\n{line}\n"
    return text


def run(command, **kwargs):
    # Its own session, so that Ctrl+C in the terminal does not kill the commands of the cleanup.
    result = subprocess.run(command, capture_output=True, text=True, start_new_session=True, **kwargs)
    if result.returncode:
        output = (result.stderr or result.stdout or "").strip()[-3000:]
        raise StackError(f"{' '.join(map(str, command))}\nfailed with code {result.returncode}:\n{output}")
    return result.stdout


class Stack:
    def __init__(self, log=print):
        self.log = log
        self.project = os.environ.get("NOVA_TEST_PROJECT", "nova-test")
        if not self.project.startswith("nova-test"):
            raise StackError("NOVA_TEST_PROJECT must start with 'nova-test', to keep other projects safe")
        self.ports = {name: int(os.environ.get(f"NOVA_TEST_{name.upper()}_PORT", port))
                      for name, port in DEFAULT_PORTS.items()}
        self.dir = RUN_DIR / self.project
        self.etc_dir, self.log_dir = self.dir / "etc", self.dir / "logs"
        for path in (self.etc_dir / "modules", self.log_dir):
            path.mkdir(parents=True, exist_ok=True)

    def container(self, service):
        return f"{self.project}-{service}"

    def image(self, name):
        return f"acore/ac-wotlk-{name}:{IMAGE_TAG}"

    def compose(self, *args):
        # Variables of the calling shell would win over the env file.
        keep = ("DOCKER_HOST", "DOCKER_CONTEXT", "DOCKER_CONFIG", "DOCKER_CERT_PATH", "DOCKER_TLS_VERIFY")
        env = {k: v for k, v in os.environ.items()
               if k in keep or not k.startswith(("DOCKER_", "COMPOSE_"))}
        return run(["docker", "compose", "-p", self.project, "--project-directory", str(SERVER_DIR),
                    "--env-file", str(self.dir / "env"), "-f", str(SERVER_DIR / "docker-compose.yml"),
                    "-f", str(self.dir / "override.yml"), *args], env=env)

    def _write_compose_files(self, external_data, config_hash=""):
        env = {
            "DOCKER_IMAGE_TAG": IMAGE_TAG,
            "DOCKER_USER_ID": os.getuid(),
            "DOCKER_GROUP_ID": os.getgid(),
            "DOCKER_DB_ROOT_PASSWORD": DB_PASSWORD,
            "DOCKER_VOL_ETC": self.etc_dir,
            "DOCKER_VOL_LOGS": self.log_dir,
        }
        for name, port in self.ports.items():
            env[f"DOCKER_{name.upper()}_EXTERNAL_PORT"] = f"127.0.0.1:{port}"
        (self.dir / "env").write_text("".join(f"{k}={v}\n" for k, v in env.items()))

        services = {name: {"container_name": self.container(name.removeprefix("ac-"))} for name in
                    ("ac-database", "ac-db-import", "ac-worldserver", "ac-authserver", "ac-client-data-init")}
        # A change of the config or the SQL recreates the server, which reads both only at startup.
        services["ac-worldserver"]["environment"] = {"NOVA_TEST_CONFIG": config_hash}
        override = {"services": services}
        if external_data:
            # The volume belongs to the user's server: nothing may download into it.
            services["ac-client-data-init"].update(image=self.image("worldserver"), entrypoint=["true"])
            override["volumes"] = {"ac-client-data": {"external": True, "name": CLIENT_DATA_VOLUME}}
        (self.dir / "override.yml").write_text(json.dumps(override, indent=2))    # JSON is YAML

    def _build(self, external_data):
        services = ["ac-db-import", "ac-worldserver", "ac-authserver"]
        if not external_data:
            services.append("ac-client-data-init")
        self.log(f"building images with tag {IMAGE_TAG} (slow without a build cache)")
        output = self.compose("build", *services)
        (self.dir / "build.log").write_text(output)

    def _write_config(self):
        """Returns a hash of what the worldserver reads at startup."""
        dist = run(["docker", "run", "--rm", "--entrypoint", "cat", self.image("worldserver"),
                    "/azerothcore/env/ref/etc/worldserver.conf.dist"])
        world = set_options(dist, WORLD_CONF)
        module = set_options(MODULE_CONF.read_text(), MODULE_OPTIONS)
        # The entrypoint copies missing files only, so an old .dist would stay forever.
        for old in self.etc_dir.rglob("*.dist"):
            old.unlink()
        (self.etc_dir / "worldserver.conf").write_text(world)
        (self.etc_dir / "modules" / "mod_land_plots.conf").write_text(module)
        sql_image = run(["docker", "image", "inspect", "-f", "{{.Id}}", self.image("db-import")])
        return hashlib.sha256((world + module + sql_image).encode()).hexdigest()[:16]

    def start_database(self, fresh=False):
        """Builds the images, starts the database and imports into it."""
        if not shutil.which("docker"):
            raise StackError("docker is not installed")
        external = subprocess.run(["docker", "volume", "inspect", CLIENT_DATA_VOLUME],
                                  capture_output=True).returncode == 0
        self._write_compose_files(external)
        if fresh:
            self.log(f"removing project {self.project} and its database")
            self.compose("down", "-v")
        self._build(external)
        self._write_compose_files(external, self._write_config())
        self.log("starting the database and importing SQL (minutes on a fresh database)")
        self.compose("up", "-d", "--no-build", "ac-database", "ac-db-import")
        code = run(["docker", "wait", self.container("db-import")]).strip()
        if code != "0":
            raise StackError(f"the database import failed:\n{self.container_log('db-import')}")

    def start_worldserver(self):
        self.log("starting the worldserver")
        self.compose("up", "-d", "--no-build", "ac-worldserver")
        # A kept server may have been restarted before; only restarts from now on are failures.
        self._restarts = {"worldserver": self._state("worldserver")[1]}

    def start_authserver(self):
        """Only once the worldserver is up: while it loads, the realm is marked as a version mismatch and the
        authserver, finding no realm, exits and is restarted."""
        self.log("starting the authserver")
        self.compose("up", "-d", "--no-build", "ac-authserver")
        self._restarts["authserver"] = self._state("authserver")[1]

    def _state(self, service):
        status, restarts = run(["docker", "inspect", "-f", "{{.State.Status}} {{.RestartCount}}",
                                self.container(service)]).split()
        return status, int(restarts)

    def down(self):
        """Stops and removes the containers; the database volume stays."""
        self.compose("down")

    def sql(self, database, statement):
        output = run(["docker", "exec", "-i", "-e", f"MYSQL_PWD={DB_PASSWORD}", self.container("database"), "mysql",
                      "-uroot", "-N", "-B", "--default-character-set=utf8mb4", database], input=statement)
        return [tuple(line.split("\t")) for line in output.split("\n") if line]

    def container_log(self, service, lines=40):
        result = subprocess.run(["docker", "logs", "--tail", str(lines), self.container(service)],
                                capture_output=True, text=True)
        return result.stdout + result.stderr

    def check_alive(self, service):
        """Raises if the container stopped or restarted since it was started."""
        state = self._state(service)
        if state != ("running", self._restarts[service]):
            raise StackError(f"{service} is not running ({state}):\n{self.container_log(service)}")
