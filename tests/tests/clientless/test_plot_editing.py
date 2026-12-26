"""A Game Master creates, renames and deletes a plot.

- test_create: the new plot is listed and stored in the characters database
- test_rename: the list and the database show the new name, so it survives a restart
- test_reshape: a game master changes the outline of an existing plot
- test_delete: the plot is gone from the list and the database
"""


def names(player):
    return {int(record[0]): record[1] for record in player.nova("PLOTS").records}


def stored(server, plot_id):
    return server.query("characters", f"SELECT name, corners FROM mod_land_plot WHERE id = {plot_id}")


def test_create(server, make_player, make_plot):
    game_master = make_player(gm=True)
    name, corners = make_plot.name(), make_plot.corners()

    reply = game_master.nova("PLOT_SAVE", 0, name, 0, corners)

    assert reply.ok, reply.message
    plot_id = int(reply.extra[0])
    make_plot.track(plot_id)
    assert names(game_master)[plot_id] == name
    assert stored(server, plot_id) == [(name, corners)]


def test_rename(server, make_player, make_plot):
    plot, game_master = make_plot(), make_player(gm=True)

    reply = game_master.nova("PLOT_SAVE", plot.id, plot.name + " new", 0, plot.corners)

    assert reply.ok, reply.message
    assert names(game_master)[plot.id] == plot.name + " new"
    assert stored(server, plot.id) == [(plot.name + " new", plot.corners)]


def test_reshape(server, make_player, make_plot):
    plot, game_master = make_plot(), make_player(gm=True)
    corners = plot.corners.rsplit(",", 1)[0]  # one corner less

    reply = game_master.nova("PLOT_SAVE", plot.id, plot.name, 0, corners)

    assert reply.ok, reply.message
    assert stored(server, plot.id) == [(plot.name, corners)]


def test_delete(server, make_player, make_plot):
    plot, game_master = make_plot(), make_player(gm=True)

    reply = game_master.nova("PLOT_DELETE", plot.id, 0)

    assert reply.ok, reply.message
    assert plot.id not in names(game_master)
    assert stored(server, plot.id) == []
