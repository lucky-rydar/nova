"""Lua unit tests of the client addon Nova; no server or game client needed.

Runs client/tests/run.sh, which uses the local Lua 5.1 or, without it, a docker container
(the first such run downloads the image and the Lua package).

- test_lua_suite: every addon file parses and all client/tests/test_*.lua checks pass
"""

import subprocess
from pathlib import Path

import pytest

RUN_SH = Path(__file__).resolve().parents[2] / "client/tests/run.sh"


def test_lua_suite():
    run = subprocess.run(
        [str(RUN_SH)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        timeout=300,
    )
    if run.returncode != 0:
        pytest.fail(f"{RUN_SH} failed (exit {run.returncode}):\n{run.stdout}", pytrace=False)
