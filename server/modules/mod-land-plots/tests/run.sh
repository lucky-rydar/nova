#!/usr/bin/env bash
# Builds and runs the tests that need no server or client.
# Usage: run.sh [test_name ...]   (no arguments: every test_*.cxx)
set -euo pipefail
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
(($#)) || set -- test_*.cxx
for test in "$@"; do
    test="${test%.cxx}.cxx"
    "${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -I../src -x c++ "$test" -o "$out/${test%.cxx}"
    "$out/${test%.cxx}"
done
