# mod-land-plots

Land ownership and player trading for AzerothCore (WoW 3.3.5a). Server-side only:
the client needs no patch and no add-on, just a realmlist pointing at the server.

**Status: prototype.** Admins create plots in game; players can preview them on the
world map and they are marked in the world. Buying, vendors, fees and base building are not implemented.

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

- **Land Registry Clerk** (by the road from Stormwind to Goldshire): marks a plot on your map.
- **Plot sign**: shows the price and marks that plot.
- A beam runs along the plot boundary on the ground or water surface.
  Short ticks point into the plot.
- A message appears when you enter or leave a plot.

| Command | Effect |
|---|---|
| `.plot list` | All plots and prices |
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
| `.plot delete <id>` | Removes a plot |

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
