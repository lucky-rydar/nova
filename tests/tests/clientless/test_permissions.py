"""What only a Game Master may do, tried by a normal player.

- test_gm_request_refused: every GM operation of the addon protocol is refused
- test_delete_command_refused: the .plot delete command does not delete the plot
"""
import pytest

GM_REQUESTS = [
    ("WHERE",),
    ("PLOT_CHECK", 0, 0, "-9500 20,-9480 20,-9480 40"),
    ("PLOT_SAVE", 0, "NT-refused", 0, "-9500 20,-9480 20,-9480 40"),
    ("PLOT_DELETE", 1, 1),
    ("DEED_GRANT", 1),
    ("ITEMS",),
    ("GIVE", 4579),
    ("MOBS", 0, 100, -100, -9400, -9600),
]


@pytest.mark.parametrize("request_", GM_REQUESTS, ids=lambda r: r[0])
def test_gm_request_refused(make_player, request_):
    reply = make_player().nova(*request_)

    assert not reply.ok
    assert reply.message == "Only a Game Master may do this."
    assert reply.records == []


def test_delete_command_refused(server, make_player, make_plot):
    plot = make_plot()

    make_player().command(f".plot delete {plot.id} force")

    assert server.query("characters", f"SELECT name FROM mod_land_plot WHERE id = {plot.id}") == [(plot.name,)]
