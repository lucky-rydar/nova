"""The Game Master's plot editor on the world map.

- test_create_and_delete_plot: three map clicks and a name, Save stores the plot, Delete removes it.
- test_show_mobs_shows_spawns: the "Show mobs" switch draws the creature spawns of the zone.
"""
import re

from framework.wait import until

# Elwynn Forest, empty of the plots of other tests; far enough apart to be distinct on the map.
CORNERS = ((-9600, -250), (-9600, -450), (-9750, -350))
TOLERANCE = 5  # yards; a screen pixel is about 4


def open_editor(game):
    game.teleport(0, -9464, 62, 57)  # Goldshire, so that the map opens on Elwynn Forest
    game.slash("/nova")
    game.widget("NovaMainWindow", "Plot editor").click()


def test_create_and_delete_plot(game, server, make_plot):
    name = make_plot.name()
    open_editor(game)
    game.widget("NovaEditor", "New plot").click()
    for x, y in CORNERS:
        game.map.click(x, y)
    game.widget("NovaEditorName").click()
    game.type(name)
    game.widget("NovaEditor", "Save").click()

    rows = until(lambda: server.query("characters", f"SELECT id, corners FROM mod_land_plot WHERE name = '{name}'"),
                 message="the saved plot in the database")
    plot_id, corners = rows[0]
    make_plot.track(plot_id)
    saved = [tuple(map(int, corner.split())) for corner in corners.split(",")]
    assert len(saved) == len(CORNERS)
    for (x, y), (saved_x, saved_y) in zip(CORNERS, saved):
        assert abs(x - saved_x) <= TOLERANCE and abs(y - saved_y) <= TOLERANCE, corners

    game.widget("NovaEditor", "Delete plot").click()
    game.widget("NovaEditor", "Yes").click()

    until(lambda: not server.query("characters", f"SELECT 1 FROM mod_land_plot WHERE id = {plot_id}"),
          message="the plot to be deleted")


def test_show_mobs_shows_spawns(game):
    open_editor(game)
    game.widget("NovaEditorMobs").click()

    editor = game.widget("NovaEditor")
    found = until(lambda: re.search(r"(\d+) spawns, level", editor.texts()), timeout=30, message="the spawn count")
    assert int(found[1]) > 100  # Elwynn Forest has thousands
