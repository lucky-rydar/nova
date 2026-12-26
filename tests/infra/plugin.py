"""Options, markers and the fixtures of the server and its players."""
import itertools
import os
import secrets
import signal
from dataclasses import dataclass
from pathlib import Path

import pytest

from infra.player import Player
from infra.server import Server

TESTS_DIR = Path(__file__).resolve().parents[1] / "tests"
PLOT_PREFIX = "NT-"    # leftovers of an aborted run are recognized by it


def pytest_addoption(parser):
    parser.addoption("--client", metavar="PATH", help="game client folder (3.3.5a); without it ui tests are skipped")
    parser.addoption("--show-game", action="store_true", help="show the game client in a window while ui tests run")
    parser.addoption("--keep-stack", action="store_true", help="leave the server running after the tests")
    parser.addoption("--fresh-db", action="store_true", help="wipe the test database before starting")


def pytest_configure(config):
    # Ctrl+C stops the run through the fixtures' teardown. Pressing it again must not cut that cleanup short.
    # pytest is not capturing yet, so the message can go to a copy of the terminal's stderr.
    terminal = os.dup(2)

    def interrupt(number, frame):
        signal.signal(signal.SIGINT, lambda *_: os.write(terminal, b"\nstill cleaning up, please wait\n"))
        os.write(terminal, b"\nstopping: closing the game and the test server, please wait\n")
        raise KeyboardInterrupt

    signal.signal(signal.SIGINT, interrupt)
    client = config.getoption("--client")
    if client:
        config.option.client = str((Path(os.environ.get("NOVA_TEST_CWD", ".")) / client).expanduser().resolve())


def pytest_collection_modifyitems(config, items):
    for item in items:
        folder = item.path.relative_to(TESTS_DIR).parts[0]
        if folder in ("unit", "clientless", "ui"):
            item.add_marker(folder)
        if folder == "ui" and not config.getoption("--client"):
            item.add_marker(pytest.mark.skip(reason="ui tests need the game client: --client PATH"))


@pytest.fixture(scope="session")
def server(request):
    reporter = request.config.pluginmanager.get_plugin("terminalreporter")
    capture = request.config.pluginmanager.get_plugin("capturemanager")

    def log(message):    # starting can take minutes, so say what is going on
        with capture.global_and_fixture_disabled():
            reporter.write_line(f"\n[stack] {message}")

    server = Server(log)
    try:    # an interrupted start has to be cleaned up too
        server.start(fresh=request.config.getoption("--fresh-db"))
        for row in server.query("characters", f"SELECT id FROM mod_land_plot WHERE name LIKE '{PLOT_PREFIX}%'"):
            server.console(f"plot delete {row[0]} force")
        yield server
        server.delete_accounts()
    finally:
        if not request.config.getoption("--keep-stack"):
            server.stop()


@pytest.fixture
def make_player(server):
    """make_player(gm=False) -> a new character of a new account, in the world."""
    players = []

    def make(gm=False):
        account = server.create_account(gm)
        player = Player(server, account, server.create_character(account))
        players.append(player)
        return player

    yield make
    for player in players:
        player.close()
        server.delete_account(player.account)


@dataclass
class Plot:
    id: int
    name: str
    corners: str    # "x y,x y,..." in whole yards


# Free land in Elwynn Forest, one 20 yard square per cell. At (-9470, 20) the server finds no ground to tell
# the zone by.
PLOT_CELLS = itertools.cycle([(-9500 + 30 * i, 20 + 30 * j) for i in range(4) for j in range(4)
                              if (i, j) != (1, 0)])


def square(x, y, side=20):
    return f"{x} {y},{x + side} {y},{x + side} {y + side},{x} {y + side}"


@pytest.fixture
def make_plot(server, make_player):
    """make_plot() -> a new plot for sale, deleted after the test.

    make_plot.name() and make_plot.corners() give a free name and outline to a test that saves a plot itself,
    make_plot.track(plot_id) has that one deleted too.
    """
    created, game_master = [], []

    class Maker:
        @staticmethod
        def name():
            return PLOT_PREFIX + secrets.token_hex(4)

        @staticmethod
        def corners():
            return square(*next(PLOT_CELLS))

        @staticmethod
        def track(plot_id):
            created.append(int(plot_id))

        def __call__(self):
            if not game_master:
                game_master.append(make_player(gm=True))
            name, corners = self.name(), self.corners()
            reply = game_master[0].nova("PLOT_SAVE", 0, name, 0, corners)
            assert reply.ok, reply.message
            self.track(reply.extra[0])
            return Plot(int(reply.extra[0]), name, corners)

    yield Maker()
    for plot_id in created:
        if server.query("characters", f"SELECT 1 FROM mod_land_plot WHERE id = {plot_id}"):
            server.console(f"plot delete {plot_id} force")
