"""The `game` fixture: the real client, logged in once per run into a fresh Game Master account.

Every test starts from a reloaded UI. A Lua error or a blocked action during a test fails it, and a
failed test leaves a screenshot and the end of the server log in tests/.run/artifacts/.
"""
from pathlib import Path

import pytest

from framework.game import Game

LOG_TAIL = 100  # lines


def save_artifacts(game, name):
    """What is on the screen and what the server last said. Never hides the failure being reported."""
    try:
        shot = game.screenshot(name)
    except Exception as problem:
        print(f"\nno screenshot: {problem}")
        return
    log = game.server.log_dir / "Server.log"
    if log.exists():
        tail = log.read_text(errors="replace").splitlines()[-LOG_TAIL:]
        shot.with_suffix(".server.log").write_text("\n".join(tail) + "\n")
    print(f"\nartifacts: {shot.parent}/{shot.stem}.*")


@pytest.fixture(scope="session")
def game_session(server, pytestconfig):
    account = server.create_account(gm=True)
    game = Game(server, account, server.create_character(account), Path(pytestconfig.getoption("--client")),
                show=pytestconfig.getoption("--show-game"))
    try:
        try:
            game.start()
        except Exception:
            if game.client.wine:
                save_artifacts(game, "login")
            raise
        yield game
    finally:
        game.close()
        server.delete_account(account)


@pytest.fixture
def game(game_session):
    game_session.reload()
    return game_session


@pytest.hookimpl(wrapper=True)
def pytest_runtest_call(item):
    game = item.funcargs.get("game")
    if game is None:
        return (yield)

    def lua_errors():
        try:
            return game.errors()
        except Exception as problem:  # a dead client: the test's own failure says more
            return [f"(could not read the client's errors: {problem})"]

    try:
        result = yield
    except KeyboardInterrupt:    # stopping: no time for screenshots
        raise
    except BaseException:
        errors = lua_errors()
        item.add_report_section("call", "Lua errors in the client", "\n".join(errors) or "none")
        save_artifacts(game, item.name)
        raise
    errors = lua_errors()
    if errors:
        save_artifacts(game, item.name)
        pytest.fail("Lua errors in the client:\n" + "\n".join(errors), pytrace=False)
    return result
