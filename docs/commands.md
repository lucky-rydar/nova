# Commands

## Server (shell, from `server/`)

| Command | What for |
|---|---|
| `docker compose up -d --build` | Build and start; also needed after changing code or SQL |
| `docker compose restart ac-worldserver` | Restart after only SQL or config changed |
| `docker compose logs -f ac-worldserver` | Watch the server log |
| `docker compose stop` | Stop, keeping the data |
| `docker compose down -v` | Stop and **erase the database** and client data |
| `modules/mod-land-plots/tests/run.sh` | Tests that need no server |
| `../tests/run.sh` | All tests, on a separate test server (`--client PATH` adds the UI tests) |
| `docker attach ac-worldserver` | Server console; leave with `Ctrl+P`, `Ctrl+Q` |

## Server console (first setup)

| Command | What for |
|---|---|
| `account create <name> <password>` | New account |
| `account set gmlevel <name> 3 -1` | Make it a Game Master |

Settings (prices and so on) live in `env/dist/etc/modules/mod_land_plots.conf`; create it once with
`cp env/dist/etc/modules/mod_land_plots.conf.dist env/dist/etc/modules/mod_land_plots.conf`.
Without it the defaults apply and the log warns about missing options.

The client needs `set realmlist 127.0.0.1` in `Data/<locale>/realmlist.wtf`. Delete its `Cache`
folder if items show old names.

## In game

Copy `client/addons/Nova` into the game's `Interface/AddOns` folder first; it is required.

| Command | What for |
|---|---|
| `/nova` | The add-on's window (or its minimap button): plots, building and the GM tools |
| `.plot list` | All plots, their status and price |
| `.plot where` | Your position and the plot you stand in |
| `.plot delete <id> [force]` | GM: remove a plot; `force` if it is owned or built on |
| `.gm on` | GM: place objects anywhere inside a plot, ignoring size, distance and limit |

Plots are sold by the Land Registry Clerk in Stormwind. Right click a building item, then the
ground, to place it. Right click the deed to move, turn or pick up what you built.
