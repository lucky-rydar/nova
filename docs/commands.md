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

## In game: players

| Command | What for |
|---|---|
| `.plot list` | All plots, who can buy them and the price |
| `.plot where` | Your position and the plot you stand in |
| `.plot show <id>` | Mark a plot on the world map |
| `.plot hide` | Remove the marks |
| `.placed pickup` | Take back your nearest object (within 30 yards) |

Plots are sold by the Land Registry Clerk in Stormwind. Right click a building item, then the
ground, to place it. Right click the deed to move, turn or pick up what you built.

## In game: Game Masters

| Command | What for |
|---|---|
| `.gm on` | Place objects anywhere inside a plot, ignoring size, distance and limit |
| `.plot create <name>` | Start a new plot |
| `.plot point` | Add a corner where you stand |
| `.plot undo` | Remove the last corner |
| `.plot cancel` | Discard the new plot |
| `.plot save` | Finish the plot |
| `.plot delete <id> [force]` | Remove a plot; `force` if it is owned or built on |
| `.plot deed <id>` | Give the selected player (or you) a new deed; the old one stops working |
| `.plot items` | IDs of everything that can be built |
| `.additem <itemId>` | Give yourself one of those items |
