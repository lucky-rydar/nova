#!/usr/bin/env bash
# Builds and runs the tests that need no server or client.
set -euo pipefail
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for test in test_*.cxx; do
    "${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -I../src -x c++ "$test" -o "$out/${test%.cxx}"
    "$out/${test%.cxx}"
done
