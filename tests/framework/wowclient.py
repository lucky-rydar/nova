"""The real 3.3.5a client as processes: a private copy of its folder, Xephyr, wine and xdotool.

All state lives under the given run directory. The source client folder is only read: the copy links
to its files, while everything the game writes (realmlist, WTF, Cache, Logs, Errors, AddOns) is ours.
Only processes started here are ever stopped: Xephyr by pid, wine by our own WINEPREFIX.
"""
import atexit
import fcntl
import os
import select
import shutil
import signal
import subprocess
import time
from pathlib import Path

TESTS = Path(__file__).resolve().parent.parent
ADDONS = {"Nova": TESTS.parent / "client" / "addons" / "Nova", "!NovaTest": TESTS / "addon" / "NovaTest"}
SIZE = (1280, 800)
WINDOW_TITLE = "World of Warcraft"
XEPHYR_TITLE = "nova-test-client"
OWN = {"wtf", "cache", "logs", "errors", "screenshots", "interface", "data"}  # not linked
CONFIG = """SET locale "{locale}"
SET realmList "{realm}"
SET accountName "{account}"
SET readTOS "1"
SET readEULA "1"
SET readTerminationWithoutNotice "1"
SET movie "0"
SET expansionMovie "0"
SET showToolsUI "1"
SET accounttype "LK"
SET hwDetect "0"
SET gxWindow "1"
SET gxResolution "{width}x{height}"
SET gxMultisample "1"
SET maxFPS "30"
SET maxFPSBk "30"
SET farclip "177"
SET groundEffectDensity "16"
SET componentTextureLevel "8"
SET uiScale "0.69999998807907"
SET useUiScale "1"
SET Sound_EnableAllSound "0"
SET showTutorials "0"
SET chatStyle "classic"
SET checkAddonVersion "0"
"""


class ClientError(Exception):
    pass


class WowClient:
    def __init__(self, source, run_dir=TESTS / ".run"):
        self.source = Path(source).expanduser().resolve()
        self.run_dir = Path(run_dir)
        self.copy = self.run_dir / "client"
        self.prefix = self.run_dir / "wineprefix"
        self.wine_log = self.run_dir / "wine.log"
        self.xephyr = self.wine = self.lock = self.env = None
        if not (self.source / "Wow.exe").is_file():
            raise ClientError(f"--client: no Wow.exe in {self.source}")

    # --- preparation ---

    def _link_tree(self, source, target, skip):
        target.mkdir(parents=True, exist_ok=True)
        for entry in source.iterdir():
            if entry.name.lower() not in skip:
                (target / entry.name).symlink_to(entry)

    def _prepare_copy(self, realm, account):
        shutil.rmtree(self.copy, ignore_errors=True)  # removes links, never follows them
        self._link_tree(self.source, self.copy, OWN)
        data = next(p for p in self.source.iterdir() if p.name.lower() == "data")
        locales = sorted(p.name for p in data.iterdir() if p.is_dir() and len(p.name) == 4)
        if not locales:
            raise ClientError(f"no locale folder in {data}")
        locale = "enUS" if "enUS" in locales else locales[0]
        self._link_tree(data, self.copy / "Data", {name.lower() for name in locales} | {"realmlist.wtf"})
        for name in locales:
            self._link_tree(data / name, self.copy / "Data" / name, {"realmlist.wtf"})
        for place in [self.copy, self.copy / "Data", *(self.copy / "Data" / name for name in locales)]:
            (place / "realmlist.wtf").write_text(f"set realmlist {realm}\n")
        (self.copy / "WTF").mkdir()
        (self.copy / "WTF" / "Config.wtf").write_text(CONFIG.format(
            locale=locale, realm=realm, account=account.upper(), width=SIZE[0], height=SIZE[1]))
        for folder, source in ADDONS.items():
            addon = self.copy / "Interface" / "AddOns" / folder
            addon.mkdir(parents=True)
            # "!NovaTest" loads first, so that it sees the errors other addons raise while loading.
            for file in source.iterdir():
                name = f"{folder}.toc" if file.suffix == ".toc" else file.name
                (addon / name).symlink_to(file)

    def _prepare_prefix(self):
        if (self.prefix / "system.reg").is_file():
            return
        with self.wine_log.open("ab") as log:
            for command in (["wineboot", "-i"], ["wineserver", "-w"]):
                subprocess.run(command, env=self.env, stdout=log, stderr=log, check=True, timeout=600)

    # --- processes ---

    def start(self, realm, account):
        missing = [tool for tool in ("Xephyr", "wine", "wineserver", "xdotool", "import") if not shutil.which(tool)]
        if missing:
            raise ClientError(f"missing programs for --client: {', '.join(missing)}")
        if not os.environ.get("DISPLAY"):
            raise ClientError("--client needs an X display (DISPLAY is not set) to host Xephyr")
        self.run_dir.mkdir(parents=True, exist_ok=True)
        self.lock = (self.run_dir / "client.lock").open("w")
        try:
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise ClientError("another test run is using the game client (tests/.run/client.lock)") from None
        self.env = dict(os.environ, WINEPREFIX=str(self.prefix), WINEDEBUG="-all", XMODIFIERS="@im=none",
                        GTK_IM_MODULE="xim", LIBGL_ALWAYS_SOFTWARE="1", __GLX_VENDOR_LIBRARY_NAME="mesa",
                        WINEDLLOVERRIDES="mscoree,mshtml=",
                        LP_NUM_THREADS="8")  # software rendering would take every core
        self._kill_leftovers()
        atexit.register(self.stop)
        self._start_xephyr()
        self._prepare_copy(realm, account)
        self._prepare_prefix()
        with self.wine_log.open("wb") as log:
            self.wine = subprocess.Popen(["wine", "Wow.exe"], cwd=self.copy, env=self.env, stdout=log,
                                         stderr=log, start_new_session=True)

    def _start_xephyr(self):
        read, write = os.pipe()
        with (self.run_dir / "xephyr.log").open("wb") as log:
            self.xephyr = subprocess.Popen(
                ["Xephyr", "-displayfd", str(write), "-screen", f"{SIZE[0]}x{SIZE[1]}", "-title", XEPHYR_TITLE,
                 "-nolisten", "tcp"], pass_fds=(write,), stdout=log, stderr=log, start_new_session=True)
        os.close(write)
        with os.fdopen(read, "r") as pipe:
            ready, _, _ = select.select([pipe], [], [], 20)
            number = pipe.readline().strip() if ready else ""
        if not number:
            raise ClientError(f"Xephyr did not start, see {self.run_dir / 'xephyr.log'}")
        (self.run_dir / "xephyr.pid").write_text(str(self.xephyr.pid))
        self.env["DISPLAY"] = f":{number}"

    def _kill_wine(self):
        if self.prefix.is_dir():
            subprocess.run(["wineserver", "-k"], env=self.env, capture_output=True, timeout=30)

    def _kill_leftovers(self):
        """What an earlier, killed run left behind."""
        self._kill_wine()
        pid_file = self.run_dir / "xephyr.pid"
        try:
            pid = int(pid_file.read_text())
            if XEPHYR_TITLE.encode() in Path(f"/proc/{pid}/cmdline").read_bytes():
                os.kill(pid, signal.SIGTERM)
        except (OSError, ValueError):
            pass
        pid_file.unlink(missing_ok=True)

    def stop(self):
        if self.env is None:
            return
        self._kill_wine()
        for process in (self.wine, self.xephyr):
            if process and process.poll() is None:
                process.terminate()
                try:
                    process.wait(10)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(10)
        (self.run_dir / "xephyr.pid").unlink(missing_ok=True)
        self.lock.close()
        self.env = None

    def check_alive(self):
        """Raises when the client is gone; WoW leaves a report in Errors/ and may keep its window."""
        reports = sorted((self.copy / "Errors").glob("*.txt"))
        if reports:
            raise ClientError(f"the game client crashed, see {reports[-1]}")
        if self.wine is None or self.wine.poll() is not None:
            raise ClientError(f"the game client is not running (closed or crashed), see {self.wine_log}")
        if self.xephyr.poll() is not None:
            raise ClientError(f"Xephyr was closed, see {self.run_dir / 'xephyr.log'}")

    # --- input and output ---

    def _xdotool(self, *args):
        self.check_alive()
        result = subprocess.run(["xdotool", *map(str, args)], env=self.env, capture_output=True, text=True,
                                timeout=60)
        if result.returncode:
            raise ClientError(f"xdotool {args[0]} failed: {result.stderr.strip()}")
        return result.stdout

    def window(self):
        """(left, top, width, height) of the game window, or None before it exists."""
        try:
            out = self._xdotool("search", "--onlyvisible", "--name", WINDOW_TITLE, "getwindowgeometry", "--shell")
        except ClientError:
            self.check_alive()
            return None
        values = dict(line.split("=") for line in out.split())
        return tuple(int(values[key]) for key in ("X", "Y", "WIDTH", "HEIGHT"))

    def key(self, name, repeat=1):
        for _ in range(repeat):
            self._xdotool("keydown", name)
            time.sleep(0.05)
            self._xdotool("keyup", name)
            time.sleep(0.05)

    def type_text(self, text):
        self._xdotool("type", "--delay", "40", text)

    def move(self, fx, fy):
        left, top, width, height = self.window()
        self._xdotool("mousemove", round(left + fx * width), round(top + fy * height))

    def press(self, button="left"):
        number = {"left": 1, "right": 3}[button]
        self._xdotool("mousedown", number)
        time.sleep(0.12)  # the game reads the mouse once per frame
        self._xdotool("mouseup", number)

    def screenshot(self, name):
        path = self.run_dir / "artifacts" / f"{name}.png"
        path.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["import", "-window", "root", str(path)], env=self.env, check=True, timeout=30)
        return path
