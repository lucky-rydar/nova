#!/usr/bin/env bash
# Runs the tests: tests/run.sh [pytest args]. Paths in the arguments are relative to tests/.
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

# pytest learns about --client only once conftest.py is loaded, and until then takes a separate PATH for a test path.
args=()
while (($#)); do
    if [[ $1 == --client && $# -gt 1 ]]; then
        args+=("--client=$2")
        shift 2
    else
        args+=("$1")
        shift
    fi
done

exec "$venv/bin/python" -m pytest "${args[@]}"
