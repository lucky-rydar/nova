#!/usr/bin/env bash
# Syntax-checks the addon and runs the Lua tests. Uses docker when Lua 5.1 is not installed.
set -euo pipefail
client="$(cd "$(dirname "$0")/.." && pwd)"

script='set -e
for file in "$1"/addons/Nova/*.lua; do luac5.1 -p "$file"; done
for test in "$1"/tests/test_*.lua; do echo "== ${test##*/}"; lua5.1 "$test"; done'

if command -v lua5.1 >/dev/null && command -v luac5.1 >/dev/null; then
    sh -c "$script" sh "$client"
else
    docker run --rm -v "$client:/client:ro" alpine:3.20 \
        sh -c 'apk add --no-cache -q lua5.1 >/dev/null && sh -c "$1" sh /client' sh "$script"
fi
