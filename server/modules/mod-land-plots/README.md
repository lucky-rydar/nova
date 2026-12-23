# mod-land-plots

Land ownership and player trading for AzerothCore (WoW 3.3.5a). Server-side only:
the client needs no patch and no add-on, just a realmlist pointing at the server.

**Status: stage 1 (prototype).** Plots can be previewed on the world map and are
marked in the world. Buying, vendors, fees and base building are not implemented.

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

## How the map highlight works

Each plot has a quest that can never be completed. Its `quest_poi_points` rows
are the polygon the client draws, and the server reads the same rows to decide
whether a position is inside the plot.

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
- The client caches quest data. After changing a polygon: `.reload quest_poi`,
  close the game, delete the client's `Cache` folder.

## Adding or moving plots

Edit `PLOTS` in `tools/gen_world_sql.py`, then:

```sh
docker cp ac-client-data-init:/azerothcore/env/dist/data/maps /tmp/maps
tools/gen_world_sql.py --maps /tmp/maps
docker compose up -d --build
```

## Tests

```sh
tests/run.sh                                  # polygon geometry, no server needed
python3 tools/smoke_client.py --selftest      # protocol math of the test client
```

`tools/smoke_client.py` is a headless 3.3.5a client for checking a local server
(login, chat commands, quest POI, gossip). See `--help`.
