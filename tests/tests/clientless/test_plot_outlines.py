"""Outlines the server refuses to save.

- test_self_intersection: a boundary that crosses itself
- test_overlap: an outline over an existing plot
- test_too_small: less than 100 square yards
"""


def refusal(server, game_master, name, corners):
    """The server's reason for not saving; fails if it saved after all."""
    check = game_master.nova("PLOT_CHECK", 0, 0, corners)
    save = game_master.nova("PLOT_SAVE", 0, name, 0, corners)

    assert not check.ok and not save.ok
    assert check.message == save.message
    assert server.query("characters", f"SELECT id FROM mod_land_plot WHERE name = '{name}'") == []
    return save.message


def test_self_intersection(server, make_player, make_plot):
    a, b, c, d = make_plot.corners().split(",")
    bow_tie = ",".join((a, c, b, d))

    reason = refusal(server, make_player(gm=True), make_plot.name(), bow_tie)

    assert reason == "The boundary crosses or touches itself."


def test_overlap(server, make_player, make_plot):
    plot = make_plot()

    reason = refusal(server, make_player(gm=True), make_plot.name(), plot.corners)

    assert reason == f'The plot overlaps or touches "{plot.name}".'


def test_too_small(server, make_player, make_plot):
    x, y = map(int, make_plot.corners().split(",")[0].split())
    five_yards = f"{x} {y},{x + 5} {y},{x + 5} {y + 5},{x} {y + 5}"

    reason = refusal(server, make_player(gm=True), make_plot.name(), five_yards)

    assert reason == "The plot is too small (at least 100 square yards)."
