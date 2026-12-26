"""C++ unit tests of the server module mod-land-plots; no server or client needed.

Each case builds and runs one test_*.cxx through the module's own tests/run.sh, so the
compiler and its flags are defined in one place. Needs g++ (or the compiler in $CXX).

- test_cxx_suite: the C++ test file compiles without warnings and all its checks pass
- test_cxx_suites_found: the module still has C++ test files, so none are silently skipped
"""

import subprocess
from pathlib import Path

import pytest

SUITE_DIR = Path(__file__).resolve().parents[3] / "server/modules/mod-land-plots/tests"
SUITES = sorted(path.stem for path in SUITE_DIR.glob("test_*.cxx"))


@pytest.mark.parametrize("suite", SUITES)
def test_cxx_suite(suite):
    run = subprocess.run(
        [str(SUITE_DIR / "run.sh"), suite],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        timeout=300,
    )
    if run.returncode != 0:
        pytest.fail(f"{suite}.cxx failed (exit {run.returncode}):\n{run.stdout}", pytrace=False)


def test_cxx_suites_found():
    assert SUITES, f"no test_*.cxx files in {SUITE_DIR}"
