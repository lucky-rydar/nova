#!/usr/bin/env python3
"""Generates data/sql/db-world/mod_land_plots.sql from the plot list below.

Plot corners are defined once, here. They become quest_poi_points (map drawing
and server-side checks) and the corner flags in the world. Ground heights are
read from the server's extracted map files:

    docker cp ac-client-data-init:/azerothcore/env/dist/data/maps /tmp/maps
    tools/gen_world_sql.py --maps /tmp/maps
"""
import argparse
import pathlib
import struct

MAP_ID = 0
WORLD_MAP_AREA_ID = 30          # WorldMapArea.dbc id of Elwynn Forest
ZONE_SORT = 12                  # quest log header: Elwynn Forest

# Coordinates are world X/Y (X grows to the north, Y grows to the west).
PLOTS = [
    {"id": 1, "name": "Stormwind Road Plot",
     "corners": [(-9465, 165), (-9305, 175), (-9330, 320), (-9440, 320)],
     "sign": (-9312, 182)},
    {"id": 2, "name": "North Meadow Plot",
     "corners": [(-9450, 335), (-9300, 335), (-9300, 415), (-9375, 415), (-9375, 495), (-9450, 495)],
     "sign": (-9306, 341)},
]
REGISTRY_NPC = (-9303, 158)
BEACON_SPACING = 8              # yards between boundary beacons; beams are straight, so keep short
BEACON_Z_OFFSET = -1.8           # beacon height relative to the ground or water surface
TICK_EVERY = 2                  # every Nth boundary beacon gets a tick pointing into the plot
TICK_LENGTH = 4                 # yards

NPC_REGISTRY = 900000
NPC_DUMMY = 900001              # never spawned; the objective of every map quest
NPC_BEACON = 900002             # invisible; chained by beams along the boundary
GO_SIGN_BASE = 900100
QUEST_BASE = 29999              # preview quest of plot N is QUEST_BASE + N
# Stock spawns reach about 5.7M, so stay above them. GUIDs are limited to 24 bits.
SPAWN_GUID_BASE = 6000000
BEACON_GUID_BASE = SPAWN_GUID_BASE + 100


class Terrain:
    SIZE = 533.33333

    def __init__(self, maps_dir):
        self.dir = pathlib.Path(maps_dir)
        self.cache = {}

    def _grid(self, gx, gy):
        if (gx, gy) not in self.cache:
            data = (self.dir / f"{MAP_ID:03}{gx:02}{gy:02}.map").read_bytes()
            offset = struct.unpack_from("<11I", data)[5]
            _, flags, low, high = struct.unpack_from("<4sIff", data, offset)
            offset += 16
            count = 129 * 129
            if flags & 1:
                v9 = [low] * count
            elif flags & 2:
                v9 = [low + v * (high - low) / 65535 for v in struct.unpack_from(f"<{count}H", data, offset)]
            elif flags & 4:
                v9 = [low + v * (high - low) / 255 for v in struct.unpack_from(f"<{count}B", data, offset)]
            else:
                v9 = struct.unpack_from(f"<{count}f", data, offset)
            self.cache[gx, gy] = v9
        return self.cache[gx, gy]

    def _data(self, x, y):
        gx, gy = int(32 - x / self.SIZE), int(32 - y / self.SIZE)
        return (self.dir / f"{MAP_ID:03}{gx:02}{gy:02}.map").read_bytes()

    def water_level(self, x, y):
        """Liquid surface at a position, or None where there is no liquid."""
        data = self._data(x, y)
        offset = struct.unpack_from("<11I", data)[7]
        if not offset:
            return None
        _, flags, global_flags, _, off_x, off_y, width, height, level = struct.unpack_from("<4sBBHBBBBf", data, offset)
        offset += 16
        cx = int(128 * (32 - x / self.SIZE)) & 127
        cy = int(128 * (32 - y / self.SIZE)) & 127
        kind = global_flags
        if not flags & 1:
            offset += 16 * 16 * 2
            kind = data[offset + (cx >> 3) * 16 + (cy >> 3)]
            offset += 16 * 16
        if not kind:
            return None
        if flags & 2:
            return level
        row, column = cx - off_y, cy - off_x
        if not (0 <= row < height and 0 <= column < width):
            return None
        return struct.unpack_from("<f", data, offset + 4 * (row * width + column))[0]

    def surface(self, x, y):
        """What a player sees: the water surface over water, the ground elsewhere."""
        ground = self.height(x, y)
        water = self.water_level(x, y)
        return ground if water is None else max(ground, water)

    def height(self, x, y):
        fx, fy = 128 * (32 - x / self.SIZE), 128 * (32 - y / self.SIZE)
        v9 = self._grid(int(32 - x / self.SIZE), int(32 - y / self.SIZE))
        i, j, a, b = int(fx) & 127, int(fy) & 127, fx % 1, fy % 1

        def h(p, q):
            return v9[p * 129 + q]

        return (h(i, j) * (1 - a) * (1 - b) + h(i + 1, j) * a * (1 - b)
                + h(i, j + 1) * (1 - a) * b + h(i + 1, j + 1) * a * b)


def boundary(corners):
    """Every corner plus evenly spaced points along each edge."""
    for (x1, y1), (x2, y2) in zip(corners, corners[1:] + corners[:1]):
        steps = max(1, round(((x2 - x1) ** 2 + (y2 - y1) ** 2) ** 0.5 / BEACON_SPACING))
        for i in range(steps):
            yield round(x1 + (x2 - x1) * i / steps, 1), round(y1 + (y2 - y1) * i / steps, 1)


def contains(corners, x, y):
    """Even-odd ray casting, only used to find which side of an edge is inside."""
    inside = False
    for (x1, y1), (x2, y2) in zip(corners, corners[1:] + corners[:1]):
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
            inside = not inside
    return inside


def ticks(corners, ring):
    """(ring index, inner point) pairs: short lines from the boundary into the plot."""
    for n in range(0, len(ring), TICK_EVERY):
        (x, y), (next_x, next_y) = ring[n], ring[(n + 1) % len(ring)]
        length = ((next_x - x) ** 2 + (next_y - y) ** 2) ** 0.5
        normal_x, normal_y = -(next_y - y) / length, (next_x - x) / length
        for side in (1, -1):
            inner = (round(x + side * normal_x * TICK_LENGTH, 1), round(y + side * normal_y * TICK_LENGTH, 1))
            if contains(corners, *inner):
                yield n, inner
                break


def quote(text):
    return "'" + text.replace("\\", "\\\\").replace("'", "''") + "'"


def insert(table, columns, rows):
    body = ",\n".join("(" + ", ".join(quote(v) if isinstance(v, str) else str(v) for v in row) + ")" for row in rows)
    return f"INSERT INTO `{table}` ({', '.join(f'`{c}`' for c in columns)}) VALUES\n{body};\n"


def generate(terrain):
    out = ["-- Generated by tools/gen_world_sql.py. Do not edit by hand.\n",
           """CREATE TABLE IF NOT EXISTS `land_plot` (
  `id` INT UNSIGNED NOT NULL,
  `name` VARCHAR(100) NOT NULL,
  `map` INT UNSIGNED NOT NULL,
  `quest_id` INT UNSIGNED NOT NULL COMMENT 'preview quest drawing the plot',
  `poi_id` INT UNSIGNED NOT NULL COMMENT 'quest_poi.id of the plot polygon',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
"""]

    out.append("""CREATE TABLE IF NOT EXISTS `land_plot_beacon` (
  `guid` INT UNSIGNED NOT NULL COMMENT 'creature.guid of a boundary beacon',
  `next_guid` INT UNSIGNED NOT NULL COMMENT 'beacon its beam points at',
  PRIMARY KEY (`guid`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
""")
    out.append("DELETE FROM `land_plot`;\n")
    out.append(insert("land_plot", ["id", "name", "map", "quest_id", "poi_id"],
                      [(p["id"], p["name"], MAP_ID, QUEST_BASE + p["id"], 0) for p in PLOTS]))

    quests = [(QUEST_BASE + p["id"], f"Land Map: {p['name']}", p) for p in PLOTS]

    out.append("\nDELETE FROM `quest_template` WHERE `ID` BETWEEN 30000 AND 30099;\n")
    rows = []
    # The 3.3.5 client draws an area only for a quest with a countable objective,
    # hence the kill requirement for a creature that is never spawned.
    for quest_id, title, _ in quests:
        rows.append((quest_id, 2, 1, 1, ZONE_SORT, 0, 0, title,
                     "View this land on your world map.",
                     "This is a land registry map, not a real quest. Abandon it when you are done looking.",
                     "", "", NPC_DUMMY, 1, "Plot marked on your map"))
    out.append(insert("quest_template",
                      ["ID", "QuestType", "QuestLevel", "MinLevel", "QuestSortID", "Flags", "AllowableRaces", "LogTitle",
                       "LogDescription", "QuestDescription", "AreaDescription", "QuestCompletionLog",
                       "RequiredNpcOrGo1", "RequiredNpcOrGoCount1", "ObjectiveText1"], rows))

    # SpecialFlags 2 (exploration/event) keeps the quest from completing by itself.
    out.append("DELETE FROM `quest_template_addon` WHERE `ID` BETWEEN 30000 AND 30099;\n")
    out.append(insert("quest_template_addon", ["ID", "SpecialFlags"], [(q[0], 2) for q in quests]))

    pois, points = [], []
    for quest_id, _, plot in quests:
        pois.append((quest_id, 0, 0, MAP_ID, WORLD_MAP_AREA_ID, 0, 0, 1))
        points.extend((quest_id, 0, n, x, y) for n, (x, y) in enumerate(plot["corners"]))
    out.append("\nDELETE FROM `quest_poi` WHERE `QuestID` BETWEEN 30000 AND 30099;\n")
    out.append(insert("quest_poi", ["QuestID", "id", "ObjectiveIndex", "MapID", "WorldMapAreaId", "Floor", "Priority", "Flags"], pois))
    out.append("DELETE FROM `quest_poi_points` WHERE `QuestID` BETWEEN 30000 AND 30099;\n")
    out.append(insert("quest_poi_points", ["QuestID", "Idx1", "Idx2", "X", "Y"], points))

    creatures = [(NPC_REGISTRY, "Land Registry Clerk", "Land Registry", 60, 60, 35, 1, 1, 2, 2, "npc_land_registry")]
    creatures.append((NPC_DUMMY, "Land Map Marker", "", 1, 1, 35, 0, 1, 2, 0, ""))
    # unit_flags: not attackable | not selectable
    creatures.append((NPC_BEACON, "Plot Beacon", "", 1, 1, 35, 0, 1, 0x02000002, 0, "npc_land_beacon"))
    out.append("\nDELETE FROM `creature_template` WHERE `entry` BETWEEN 900000 AND 900099;\n")
    out.append(insert("creature_template", ["entry", "name", "subname", "minlevel", "maxlevel", "faction", "npcflag",
                                            "unit_class", "unit_flags", "flags_extra", "ScriptName"], creatures))
    # Borrow the look of a Stormwind auctioneer.
    out.append("DELETE FROM `creature_template_model` WHERE `CreatureID` BETWEEN 900000 AND 900099;\n")
    # 11686 is the stock invisible model.
    out.append("INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`) "
               f"VALUES ({NPC_BEACON}, 0, 11686, 1, 1);\n")
    for entry in (NPC_REGISTRY, NPC_DUMMY):
        out.append("INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`) "
                   f"SELECT {entry}, 0, `CreatureDisplayID`, 1, 1 FROM `creature_template_model` WHERE `CreatureID` = 8670 AND `Idx` = 0;\n")

    out.append("\nDELETE FROM `gameobject_template` WHERE `entry` BETWEEN 900000 AND 900199;\n")
    objects = [(GO_SIGN_BASE + p["id"], 10, 6134, f"For Sale: {p['name']}", 1, "go_land_plot_sign") for p in PLOTS]
    out.append(insert("gameobject_template", ["entry", "type", "displayId", "name", "size", "ScriptName"], objects))

    spawns = []
    for plot in PLOTS:
        spawns.append((GO_SIGN_BASE + plot["id"], *plot["sign"]))
    out.append(f"DELETE FROM `gameobject` WHERE `guid` BETWEEN {SPAWN_GUID_BASE} AND {SPAWN_GUID_BASE + 999} "
               "AND `id` BETWEEN 900000 AND 900199;\n")
    out.append(insert("gameobject", ["guid", "id", "map", "position_x", "position_y", "position_z", "rotation3", "spawntimesecs"],
                      [(SPAWN_GUID_BASE + n, entry, MAP_ID, x, y, round(terrain.height(x, y), 2), 1, 120)
                       for n, (entry, x, y) in enumerate(spawns)]))

    x, y = REGISTRY_NPC
    out.append(f"DELETE FROM `creature` WHERE `guid` BETWEEN {SPAWN_GUID_BASE} AND {SPAWN_GUID_BASE + 999} "
               f"AND `id` = {NPC_REGISTRY};\n")
    out.append(insert("creature", ["guid", "id", "map", "position_x", "position_y", "position_z", "orientation", "spawntimesecs"],
                      [(SPAWN_GUID_BASE, NPC_REGISTRY, MAP_ID, x, y, round(terrain.height(x, y) + 0.1, 2), 0, 120)]))

    positions, links = [], []
    for plot in PLOTS:
        ring = list(boundary(plot["corners"]))
        first = BEACON_GUID_BASE + len(positions)
        for n, position in enumerate(ring):
            links.append((first + n, first + (n + 1) % len(ring)))
            positions.append(position)
        # A beacon draws one beam only, so each tick needs its own beacon aiming at the boundary.
        for n, inner in ticks(plot["corners"], ring):
            links.append((BEACON_GUID_BASE + len(positions), first + n))
            positions.append(inner)
    out.append(f"DELETE FROM `creature` WHERE `guid` BETWEEN {BEACON_GUID_BASE} AND {BEACON_GUID_BASE + 899} "
               f"AND `id` = {NPC_BEACON};\n")
    out.append(insert("creature", ["guid", "id", "map", "position_x", "position_y", "position_z", "orientation", "spawntimesecs"],
                      [(BEACON_GUID_BASE + n, NPC_BEACON, MAP_ID, x, y, round(terrain.surface(x, y) + BEACON_Z_OFFSET, 2), 0, 120)
                       for n, (x, y) in enumerate(positions)]))
    out.append("DELETE FROM `land_plot_beacon`;\n")
    out.append(insert("land_plot_beacon", ["guid", "next_guid"], links))

    out.append("\nDELETE FROM `npc_text` WHERE `ID` IN (900000, 900001);\n")
    out.append(insert("npc_text", ["ID", "text0_0", "text0_1", "Probability0"], [
        (900000, "Land is for sale. Which plot would you like to see on your map?", "Land is for sale. Which plot would you like to see on your map?", 1),
        (900001, "This land is for sale.", "This land is for sale.", 1)]))

    out.append("\nDELETE FROM `command` WHERE `name` IN ('plot where', 'plot list', 'plot show', 'plot hide');\n")
    out.append(insert("command", ["name", "security", "help"], [
        ("plot where", 0, "Syntax: .plot where. Shows your position and the plot you stand in."),
        ("plot list", 0, "Syntax: .plot list. Lists all plots."),
        ("plot show", 0, "Syntax: .plot show #id. Marks a plot on your world map."),
        ("plot hide", 0, "Syntax: .plot hide. Removes all land maps from your quest log.")]))
    return "".join(out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--maps", required=True, help="directory with the server's extracted .map files")
    args = parser.parse_args()
    target = pathlib.Path(__file__).resolve().parent.parent / "data/sql/db-world/mod_land_plots.sql"
    target.write_text(generate(Terrain(args.maps)))
    print(f"wrote {target}")
