# mod-land-plots

Land ownership and player trading for AzerothCore (WoW 3.3.5a). The client needs no patch, only a
realmlist pointing at the server and the **Nova add-on**: copy `client/addons/Nova` of this repository
into the game's `Interface/AddOns` folder. The add-on is required; without it the clerk and
the deeds do nothing but ask for it.

**Status: prototype.** Admins create plots in game; players see them on the
world map, buy them for gold and trade the deed.

## Build and install (Docker)

The module lives in `azerothcore-wotlk/modules/mod-land-plots`. From the core folder:

```sh
docker compose up -d --build
```

The first start imports the databases (including this module's SQL) and
downloads the client data the server needs.

Create an account in the server console:

```sh
docker attach ac-worldserver      # leave with Ctrl-P Ctrl-Q, not Ctrl-C
account create NAME PASSWORD
account set gmlevel NAME 3 -1
```

## Configuration

Copy `env/dist/etc/modules/mod_land_plots.conf.dist` to `mod_land_plots.conf`
in the same folder, edit it, then run `.reload config`.

| Option | Default | Meaning |
|---|---|---|
| `LandPlots.Enable` | 1 | Clerk, deeds and add-on requests |
| `LandPlots.Announce` | 1 | Message when entering or leaving a plot |
| `LandPlots.Boundary.BeamSpell` | 40227 | Beam effect of the boundary line, 0 disables |
| `LandPlots.Price.Default` | 1000000 | Plot price in copper (100 gold) |
| `LandPlots.Price.<id>` | unset | Price of one plot |

## In game

`/nova` or the minimap button opens the add-on's main window.

- **World map**: the add-on draws the plots.
- **Land Registry Clerk** (inside Stormwind City): right click to open the registry and buy a plot.
  Buying works within 15 yards of the clerk.
- **Building**: right click a placeable item and click the ground. Right click the deed to move, turn,
  raise, lower or pick up what stands on the plot. Directions are relative to where your character faces.
- **Catalogue**: about 150 buildings and decorations, listed in the world table `mod_land_placeable`
  (`data/sql/db-world/mod_land_plots_catalogue.sql`). To remove one, delete its row there and restart.
  They are pure decoration: nothing but the service NPCs can be clicked. In GM mode you can put them
  anywhere inside a plot, ignoring size, distance and the object limit.
- **Deed**: whoever has it in bags or bank owns the plot. In mail, on the auction house or in a guild
  bank the plot is frozen. A destroyed deed puts the plot up for sale again (within a minute after the
  character is saved). The client caches item names: delete its `Cache` folder if a deed shows an old one.
- A beam runs along the plot boundary on the ground or water surface.
  Short ticks point into the plot.
- A message appears when you enter or leave a plot.

| Command | Effect |
|---|---|
| `.plot list` | All plots, their status and prices |
| `.plot where` | Your position and the plot you stand in |
| `.plot delete <id> [force]` | GM: removes a plot; `force` if it is owned or built on |

## Creating plots (GM)

Plots are created, renamed, reshaped and deleted in the add-on's editor; it also gives deeds and
catalogue items. A plot has 3 to 64 points, sides of at
least 3 yards, 100 to 250000 square yards, at most 600 yards across and 2400 around. It may not cross
itself or touch another plot, and needs a zone with a world map (no instances). There can be 100
plots. A new outline that would leave a placed object outside is refused. Saving warns about quest
givers and vendors inside. The editor's "Show mobs" switch draws the
spawns of hostile and neutral creatures of the shown zone under the outline.

Plots are stored in the characters database (`mod_land_plot`), so reapplying world SQL
keeps them. The world markers are derived from that table by the server and are never written to
the `creature` or `gameobject` tables. Edits made to the table by hand take effect after a restart.

## Add-on protocol

The add-on whispers itself addon messages with the prefix `NOVA`; the module answers them and never
trusts their content. The wire format is in `src/NovaProtocol.h`, the operations in
`src/LandPlotApi.cpp`.

## Tests

```sh
tests/run.sh                                  # protocol, geometry, plot rules and marker layout
python3 ../../../tests/framework/protocol.py --selftest   # protocol math of the test client
```

`tests/framework/protocol.py` of the repository root is a headless 3.3.5a client for checking a
local server (login, chat commands, quest POI, gossip). See `--help`. Tests against a live server
are run by `tests/run.sh` of the repository root.
