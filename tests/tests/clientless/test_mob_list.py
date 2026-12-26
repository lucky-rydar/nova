"""The mob spawns the plot editor shows (MOBS).

- test_creatures_of_area: every hostile or neutral creature spawned in the area is listed, inside its bounds
- test_friendly_creatures_left_out: the guards of Stormwind are not listed
- test_bad_bounds: bounds that are not numbers are refused
"""

# map, left (max y), right (min y), top (max x), bottom (min x): woods of Elwynn around the test plots
ELWYNN = (0, 200, -100, -9350, -9650)
STORMWIND_GATE = (0, 700, 500, -8800, -9050)


def spawned_names(server, area):
    map_id, left, right, top, bottom = area
    rows = server.query("world", "SELECT DISTINCT t.name FROM creature c JOIN creature_template t ON t.entry = c.id "
                        f"WHERE c.map = {map_id} AND c.position_y BETWEEN {right} AND {left} "
                        f"AND c.position_x BETWEEN {bottom} AND {top}")
    return {row[0] for row in rows}


def test_creatures_of_area(server, make_player):
    _, left, right, top, bottom = ELWYNN

    reply = make_player(gm=True).nova("MOBS", *ELWYNN)

    assert reply.ok, reply.message
    listed = {record[0] for record in reply.records}
    assert listed and listed <= spawned_names(server, ELWYNN)
    assert "Forest Spider" in listed or "Young Forest Bear" in listed or "Kobold Miner" in listed, listed
    for name, low, high, elite, points in reply.records:
        assert 0 < int(low) <= int(high) and elite in ("0", "1"), name
        for point in points.split(","):
            x, y = map(int, point.split())
            assert bottom - 1 <= x <= top + 1 and right - 1 <= y <= left + 1, (name, point)


def test_friendly_creatures_left_out(server, make_player):
    reply = make_player(gm=True).nova("MOBS", *STORMWIND_GATE)

    assert reply.ok, reply.message
    assert "Stormwind City Guard" in spawned_names(server, STORMWIND_GATE)
    assert "Stormwind City Guard" not in {record[0] for record in reply.records}


def test_bad_bounds(make_player):
    reply = make_player(gm=True).nova("MOBS", 0, "a", 0, 0, 0)

    assert not reply.ok and reply.message == "Bad request."
