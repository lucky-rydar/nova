#!/usr/bin/env bash
# Runs the tests: tests/run.sh [pytest args]. Paths in the arguments are relative to tests/tests/.
# Everything it needs is created under tests/.run/.
set -euo pipefail

export NOVA_TEST_CWD="$PWD"    # --client is relative to where run.sh was called
cd "$(dirname "$(readlink -f "$0")")"

venv=.run/venv
if ! cmp -s requirements.txt "$venv/requirements.txt"; then
    python3 -m venv "$venv"
    "$venv/bin/pip" install --quiet --disable-pip-version-check -r requirements.txt
    cp requirements.txt "$venv/requirements.txt"
fi

export PYTHONPATH="$PWD"    # for the infra package
config=$PWD/pytest.ini
root=$PWD
cd tests
exec "$root/$venv/bin/python" -m pytest -c "$config" --rootdir="$root" "$@"
