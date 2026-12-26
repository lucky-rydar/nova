---
name: writing-tests
description: Use when adding a test to this repo, changing one, or fixing a failing one (unit, clientless or ui level).
---

# Writing tests

## Choose the level

Take the lowest level that can see the behaviour.

| Level | For | Where |
|---|---|---|
| unit | Logic with no server: geometry, rules, protocol encoding, add-on Lua | `server/modules/mod-land-plots/tests/test_*.cxx`, `client/tests/test_*.lua` |
| clientless | What the server does: requests, permissions, database, money, items | `tests/tests/clientless/test_*.py` |
| ui | What the player sees and clicks: windows, buttons, world map, add-on Lua errors | `tests/tests/ui/test_*.py` |

Review with the `reviewing-tests` skill, then run with `running-tests`.

Test files are in `tests/tests/`; everything they are built on (fixtures, API, test add-on) is in `tests/infra/`.

## File format (pytest files under `tests/tests/`, enforced by `tests/tests/test_format.py`)

1. Module docstring first, with one line `- test_name: what is checked` for every test, and no others.
2. Then imports, then this file's helpers and constants, then tests.
3. At most 150 lines. Split by topic when it grows.
4. `clientless/` and `ui/`: no `subprocess`, `socket`, `os.system`, `time.sleep`. Wait with
   `infra.wait.until(predicate, timeout=10, message="...")`, which returns the truthy value or raises
   `AssertionError`.

A helper used by one file stays in that file, with a comment if it is not obvious. Move it into
`tests/infra/` only when several files need it, and keep that API small.

## Unit

No pytest code needed: `tests/tests/unit/` runs every `test_*.cxx` of the module (auto-discovered) and the whole
`client/tests/run.sh`. C++ uses `check.h` (files are `.cxx` because the core compiles every `.cpp` in a
module):

```cpp
#include "LandPolygon.h"
#include "check.h"

int main()
{
    LandPlots::Polygon const square = { { -100, 0 }, { -100, 100 }, { 0, 100 }, { 0, 0 } };
    CHECK(LandPlots::Contains(square, { -50, 50 }));
    return Report("polygon");
}
```

A Lua test is a plain script like `client/tests/test_geometry.lua`, run by `lua5.1`; it must exit non-zero
on failure.

## Clientless

Fixtures (`tests/infra/plugin.py`):

- `server`: `console(command)` (SOAP, leading dot optional, raises on failure), `query(db, sql)` with db
  `"auth"`, `"characters"` or `"world"` (rows as tuples of strings), `log_dir`.
- `make_player(gm=False)`: a new character of a new account, logged in. `name`, `account`,
  `nova(op, *args)` returning `ok`, `message`, `extra`, `records`; `nova_send` / `nova_reply` for concurrent
  requests; `command(text)` returns system messages; `talk_to(entry)`, `wait_push(op)`, `walk(x, y, z)`;
  `teleport(map, x, y, z)` and `set_money(copper)` relog the character, so call them before opening a window.
- `make_plot()`: a plot for sale (`id`, `name`, `corners`). `make_plot.name()`, `make_plot.corners()` and
  `make_plot.track(plot_id)` are for tests that save a plot themselves.
- `infra.registry.open_registry(player)`: stands the player at the clerk and opens his window.

```python
def test_buy_without_money(server, make_player, make_plot):
    plot, player = make_plot(), make_player()
    player.set_money(999999)
    open_registry(player)

    reply = player.nova("BUY", plot.id)

    assert not reply.ok and reply.message == "You do not have enough money."
```

The server writes accounts, characters and items in the background: read such rows with `wait.until`.

## UI

Fixture `game` (`tests/infra/ui_plugin.py`): the real client on a Game Master account.

- `slash(line)`, `press(key)` (X key names), `type(text)`, `teleport(map, x, y, z)`
- `widget(window_name, text=None)`: waits until visible. A `Widget` has `click(button="left")`,
  `widget(text)`, `text()`, `texts()`, `visible()`, `enabled()`, `checked()`
- `map.click(world_x, world_y)` (plot editor open), `bag_item(item_id_or_name_part)`
- `lua(code)`: returns `tostring()` of the first return value, so compare strings. Use it to observe; act
  through real clicks and keys. `screenshot(name)`, `errors()`

```python
def test_gm_sees_every_button(game):
    game.slash("/nova")

    for text in ("Plots", "Plot editor", "Items"):
        assert game.widget("NovaMainWindow", text).enabled(), text
```

Widget names and texts come from `client/addons/Nova/*.lua`. A Lua error or blocked action in the client
fails the test by itself. There is no non-GM UI fixture.

## Data and cleanup

- `make_player` deletes its accounts, `make_plot` its plots. Plots are named `NT-...`; leftovers of an
  aborted run are deleted when the next one starts, so name every plot with `make_plot.name()`.
- Anything else a test creates or changes on the server, it removes or restores itself.
- UI: one client and character serve the whole run. Only the UI is reloaded between tests: position, money
  and bags stay, so set up what you rely on and do not assume empty bags (see `ui/test_deed.py`).
- Tests must not depend on each other or on their order.

## Fixing a failing test

First decide which is wrong, from the failure output, server logs and (ui) screenshot:

- **Test or infrastructure**: it looks for something that was renamed or changed on purpose, races the server or
  client (add a `wait.until` on the real condition, not a longer pause), or depends on leftover state.
- **Product regression**: the server or add-on no longer does what the docstring line says. Fix the product
  or report it.

Never weaken or delete an assertion, widen a tolerance, or add a retry or skip to get green. Change expected
behaviour only when the change was intended, and update the docstring line with it.

## xfail

Only for a confirmed product bug that is not being fixed now; tell the user about it. Keep the assertion of
the correct behaviour and say in a comment where the bug is:

```python
# Manage.lua keeps the old name after a rename. Remove the mark once fixed.
@pytest.mark.xfail(strict=True, raises=AssertionError, reason="bug: the window shows the old plot name")
```

Always `strict=True` (a fixed bug then fails the run until the mark is removed) and `raises=AssertionError`
(a crash or broken setup still fails). Keep its waits short.
