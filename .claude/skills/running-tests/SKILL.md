---
name: running-tests
description: Use when running this repo's tests, reading their results or logs, diagnosing a run that will not start, or cleaning up the test server.
---

# Running tests

`tests/run.sh [pytest args]` creates its venv, builds and starts its own AzerothCore with the module, and
creates accounts. Test paths are relative to `tests/tests/`. Everything generated is in `tests/.run/`.

## Requirements

- Linux, Python 3.12 with `venv` (the first run installs pytest with pip).
- unit: `g++` (or `$CXX`); `lua5.1` and `luac5.1`, otherwise docker is used for the Lua tests.
- clientless and ui: docker with compose v2; ports 3316, 3734, 8095, 7888 free on 127.0.0.1.
- ui: a 3.3.5a client folder (with `Wow.exe`), `Xvfb` (apt package `xvfb`), `wine`, `wineserver`, `xdotool`,
  ImageMagick `import`.

UI tests run without a window, in Xvfb. With `--show-game`, or when Xvfb is not installed, the game is shown
in a Xephyr window (`nova-test-client`, needs `Xephyr` and an X `DISPLAY`): do not move the mouse over it or
type into it. Ask before installing anything that is missing.

## Commands

```sh
tests/run.sh unit test_format.py                 # no server
tests/run.sh clientless                          # server, headless players
tests/run.sh --client PATH                       # everything
tests/run.sh --client PATH ui                    # ui only
tests/run.sh clientless/test_buying.py::test_buy # one test
tests/run.sh clientless -k money -x              # any pytest option
```

A relative `--client` PATH is relative to where you called `run.sh`. Without `--client`, UI tests are
skipped: that is not a UI pass.

| Option | Effect |
|---|---|
| `--show-game` | Watch the UI tests in a window |
| `--keep-stack` | Leave the server running afterwards (faster reruns, inspection) |
| `--fresh-db` | `down -v` of the test project first: empty database, slow import |

One run at a time: runs share the server (the first to finish stops it) and the client copy (locked).

## Duration

With images built and the database imported, the whole suite takes about 2 minutes. The first build
compiles the entire core and is far slower; `--fresh-db` and SQL changes add import time (minutes).
Run in the background when a build or import is likely.

## Results

- The summary at the end lists every skip, failure and xfail. `xfailed` is a known bug (the reason says
  which); `XPASS(strict)` means it is fixed: remove the mark.
- `[stack] ...` lines show startup progress.
- UI failure: `tests/.run/artifacts/<test>.png` (look at it) and `<test>.server.log`; client Lua errors are
  in the report section "Lua errors in the client". `login.png` is a failure to get into the world. An
  xfailed UI test leaves artifacts too. Clientless failures save none.
- Server: `tests/.run/<project>/logs/Server.log` and `ui-bridge.log`; `build.log` next to `logs/`;
  `docker logs nova-test-worldserver`.
- Client: `tests/.run/wine.log`, `xserver.log`, `client/Errors/`.

`<project>` is `nova-test` unless `NOVA_TEST_PROJECT` is set. To use a second stack, set it to another name
starting with `nova-test`, together with `NOVA_TEST_DB_PORT`, `NOVA_TEST_AUTH_PORT`, `NOVA_TEST_WORLD_PORT`
and `NOVA_TEST_SOAP_PORT`.

## Common failures

| Message | Meaning |
|---|---|
| `docker compose ... failed with code` | Build or start failed (compile error, port in use); read the output |
| `the database import failed` | Bad SQL; its log follows |
| `worldserver is not running` / `authserver is not running` | It crashed or restarted; its log follows |
| `mod-land-plots did not load` | See `Server.log` |
| `not reached within N s: ...` | A wait timed out: the text names what never happened |
| `cannot click X: the mouse is over Y` | Something covers the widget, or the mouse was moved |
| `missing programs for --client`, `showing the game needs an X display` | See Requirements |
| `another test run is using the game client` | Wait for it, or find the leftover pytest process |
| `the game client crashed` / `is not running` | See `client/Errors/`, `wine.log` |
| `the game client did not answer` | Client hung, on a loading screen, or the test add-on is not loaded |

## Cleaning up

The server is stopped after a run (the database volume stays), except with `--keep-stack`. Ctrl+C stops a
run and cleans up the same way; it takes a few seconds. From the repo root, for your own project only:

```sh
p=nova-test
docker compose -p $p --project-directory server --env-file tests/.run/$p/env \
  -f server/docker-compose.yml -f tests/.run/$p/override.yml down    # add -v to erase its database
```

A killed run's X server and wine are stopped by the next UI run. Never run docker commands against `ac-*`
containers or `server_*` volumes, and never `pkill` wine, Xvfb or Xephyr: they may be the user's.
