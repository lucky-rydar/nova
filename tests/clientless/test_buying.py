"""Buying a plot at the Land Registry Clerk.

- test_buy_without_clerk: a player who has not talked to the clerk is refused
- test_buy_too_far: a player who walked away from the open registry is refused
- test_buy_without_money: one copper short is refused and nothing is taken
- test_buy: the price is taken, the deed is in the bags and recorded, the list shows the owner
"""
from framework import wait
from framework.registry import CLERK_SPOT, open_registry

TOO_FAR = "You must be next to the Land Registry Clerk."


def money(server, player):
    return int(server.query("characters", f"SELECT money FROM characters WHERE name = '{player.name}'")[0][0])


def deed_owners(server, plot):
    """Names of the characters that have the recorded deed of the plot in their inventory."""
    return server.query("characters", "SELECT c.name FROM mod_land_deed d JOIN character_inventory i "
                        f"ON i.item = d.item_guid JOIN characters c ON c.guid = i.guid WHERE d.plot_id = {plot.id}")


def test_buy_without_clerk(server, make_player, make_plot):
    plot, player = make_plot(), make_player()
    player.set_money(2000000)

    reply = player.nova("BUY", plot.id)

    assert not reply.ok and reply.message == TOO_FAR
    assert deed_owners(server, plot) == []


def test_buy_too_far(server, make_player, make_plot):
    plot, player = make_plot(), make_player()
    player.set_money(2000000)
    open_registry(player)
    _, x, y, z = CLERK_SPOT

    player.walk(x, y + 30, z)
    reply = player.nova("BUY", plot.id)

    assert not reply.ok and reply.message == TOO_FAR
    assert money(server, player) == 2000000
    assert deed_owners(server, plot) == []


def test_buy_without_money(server, make_player, make_plot):
    plot, player = make_plot(), make_player()
    player.set_money(999999)
    open_registry(player)

    reply = player.nova("BUY", plot.id)

    assert not reply.ok and reply.message == "You do not have enough money."
    assert money(server, player) == 999999
    assert deed_owners(server, plot) == []


def test_buy(server, make_player, make_plot):
    plot, player = make_plot(), make_player()
    player.set_money(1500000)
    open_registry(player)

    reply = player.nova("BUY", plot.id)

    assert reply.ok, reply.message
    wait.until(lambda: deed_owners(server, plot) == [(player.name,)], message="the deed is saved")
    assert money(server, player) == 500000
    listed = {int(record[0]): record for record in player.nova("PLOTS").records}
    assert listed[plot.id][3:6] == ["1", "1", "0"]    # sold, mine, not frozen
