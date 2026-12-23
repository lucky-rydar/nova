#!/usr/bin/env bash
# Builds and runs the tests that need no server or client.
set -euo pipefail
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -I../src -x c++ test_polygon.cxx -o "$out/test_polygon"
"$out/test_polygon"
