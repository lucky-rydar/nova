# mod-land-plots

Land ownership and player trading for AzerothCore (WoW 3.3.5a). Server-side only:
the client needs no patch and no add-on, just a realmlist pointing at the server.

**Status: prototype.** Admins create plots in game; players can preview them on the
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
| `LandPlots.Enable` | 1 | Registry menu, signs and previews |
| `LandPlots.Announce` | 1 | Message when entering or leaving a plot |
| `LandPlots.Boundary.BeamSpell` | 40227 | Beam effect of the boundary line, 0 disables |
| `LandPlots.Price.Default` | 1000000 | Plot price in copper (100 gold) |
| `LandPlots.Price.<id>` | unset | Price of one plot |

## In game

- **Land Registry Clerk** (inside Stormwind City): lists plots, marks one on your map and sells it for gold.
- **Building**: right click a placeable item and click the ground. Right click the deed to move, turn,
  raise, lower or pick up what stands on the plot. Directions are relative to where your character faces.
- **Catalogue**: about 150 buildings and decorations, listed in the world table `mod_land_placeable`
  (`data/sql/db-world/mod_land_plots_catalogue.sql`). To remove one, delete its row there and restart.
  They are pure decoration: nothing but the service NPCs can be clicked. In GM mode you can put them
  anywhere inside a plot, ignoring size, distance and the object limit.
- **Plot sign**: shows whether the plot is for sale, yours or owned, and marks it.
- **Deed**: whoever has it in bags or bank owns the plot. In mail, on the auction house or in a guild
  bank the plot is frozen. A destroyed deed puts the plot up for sale again (within a minute after the
  character is saved). The client caches item names: delete its `Cache` folder if a deed shows an old one.
- A beam runs along the plot boundary on the ground or water surface.
  Short ticks point into the plot.
- A message appears when you enter or leave a plot.

| Command | Effect |
|---|---|
| `.plot list` | All plots, their status and prices |
| `.plot show <id>` | Adds the plot's map quest |
| `.plot hide` | Removes all land map quests |
| `.plot where` | Your position and the plot you stand in |

## Creating plots (GM)

| Command | Effect |
|---|---|
| `.plot create <name>` | Starts a draft |
| `.plot point` | Adds a corner where you stand; the boundary preview appears in the world |
| `.plot undo` | Removes the last corner |
| `.plot cancel` | Discards the draft (so does logging out) |
| `.plot save` | Checks the draft and activates it at once |
| `.plot delete <id> [force]` | Removes a plot; `force` if it is owned or built on |
| `.plot deed <id>` | Gives the selected player (or you) a new deed; the old one becomes void |

Walk the boundary in order. The sign is placed near the first corner. A plot has 3 to 32
corners, sides of at least 3 yards, 100 to 250000 square yards, at most 600 yards across
and 2400 around. It may not cross itself or touch another plot, and needs a zone with a
world map (no instances). There can be 100 plots. Saving warns about quest givers and
vendors inside.

Plots are stored in the characters database (`mod_land_plot`), so reapplying world SQL
keeps them. The quest POI and the world markers are derived from that table by the server;
markers are never written to the `creature` or `gameobject` tables. Edits made to the
table by hand take effect after a restart.

## How the map highlight works

Each plot gets one of 100 pre-made quests that can never be completed. The server
writes the plot's corners to `quest_poi_points`, which is the polygon the client draws,
and uses the same corners to decide whether a position is inside the plot.

Checked with a real 3.3.5a client:

- The area is drawn only if the quest has a countable objective and the POI's
  `ObjectiveIndex` points at it. An `AreaDescription` line with index 16 is not enough.
- Several polygons of one quest are drawn at the same time.
- Concave shapes are correct; corners are slightly rounded.
- Only the quest selected on the world map is filled, and nothing shows on the minimap.
- On a zone map (Elwynn) a 60x60 yard plot is hidden behind the quest number marker,
  150x150 is visible around it, 250x250 is clearly readable.

Limits of the technique:

- The area is visible only while the quest is in the log (25 quests at most).
- The colour cannot be changed.
- The client caches quest data. A new plot can reuse the quest of a deleted one; if the
  map shows the old shape, close the game and delete the client's `Cache` folder.

## Tests

```sh
tests/run.sh                                  # geometry, plot rules and marker layout, no server needed
python3 tools/smoke_client.py --selftest      # protocol math of the test client
```

`tools/smoke_client.py` is a headless 3.3.5a client for checking a local server
(login, chat commands, quest POI, gossip). See `--help`.
