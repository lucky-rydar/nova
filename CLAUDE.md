# wotlk-extended

Land ownership and player trading for a WoW 3.3.5a (AzerothCore) server.

## Language

- All code, comments, docs, in-game texts and commit messages are written in English.
- Reply to the user in the language the user writes in.

## Map

- `server/` - AzerothCore fork; follow `server/AGENTS.md` there.
- `server/modules/mod-land-plots/` - the server module (C++, SQL); C++ unit tests in its `tests/`.
- `client/addons/Nova/` - the game client add-on; Lua unit tests in `client/tests/`.
- `tests/` - the pytest subproject: `infra/` (fixtures, the API tests use, the test-only add-on) and
  `tests/` with the tests: `unit/`, `clientless/` (headless players), `ui/` (real client).
- `docs/commands.md` - commands for running and playing.

## Tests

| Changed | Run |
|---|---|
| Pure C++ logic, add-on Lua without UI | `tests/run.sh unit test_format.py` |
| Server behaviour, SQL, config, add-on protocol | `tests/run.sh unit clientless test_format.py` |
| Add-on UI, `tests/infra/addon/`, `tests/infra/game.py` or `wowclient.py` | `tests/run.sh --client PATH` |
| Before calling a feature done | `tests/run.sh --client PATH` (everything) |

Skills: `writing-tests` (add or fix a test), `reviewing-tests` (check it before the first run),
`running-tests` (requirements, options, results, cleanup).

## Safety

Tests run their own server (docker project `nova-test*`). Never touch the user's running server (containers
`ac-*`, its volumes, `server/env`) or write into the game client folder.
