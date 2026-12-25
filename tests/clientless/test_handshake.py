"""The Nova handshake and the plot list.

- test_hello_of_player: a normal account is greeted as not a Game Master
- test_hello_of_game_master: a GM account is told that it is one
- test_unknown_request: an operation the module does not know is refused
- test_plot_list: a plot for sale is listed with its name, map, price and corners
"""


def test_hello_of_player(make_player):
    reply = make_player().nova("HELLO")

    assert reply.ok
    assert reply.extra == ["0"]


def test_hello_of_game_master(make_player):
    reply = make_player(gm=True).nova("HELLO")

    assert reply.ok
    assert reply.extra == ["1"]


def test_unknown_request(make_player):
    reply = make_player().nova("NO_SUCH_OP")

    assert not reply.ok
    assert reply.message == "Unknown request."


def test_plot_list(make_player, make_plot):
    plot = make_plot()

    reply = make_player().nova("PLOTS")

    assert reply.ok
    listed = {int(record[0]): record[1:] for record in reply.records}
    # name, map, sold, mine, frozen, price, corners
    assert listed[plot.id] == [plot.name, "0", "0", "0", "0", "1000000", plot.corners]
