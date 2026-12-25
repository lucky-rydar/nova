"""Two players want the same plot.

- test_one_plot_one_owner: of two requests sent at once one succeeds, the other keeps the money
- test_bought_plot_is_listed_as_sold: the other player sees the plot as sold and not theirs
"""
from framework import wait
from framework.registry import open_registry


def buyers(make_player):
    players = [make_player(), make_player()]
    for player in players:
        player.set_money(1000000)
        open_registry(player)
    return players


def test_one_plot_one_owner(server, make_player, make_plot):
    plot, players = make_plot(), buyers(make_player)

    requests = [(player, player.nova_send("BUY", plot.id)) for player in players]
    replies = [(player, player.nova_reply(request)) for player, request in requests]

    winners = [player for player, reply in replies if reply.ok]
    assert len(winners) == 1
    loser = next(player for player in players if player is not winners[0])
    assert [r.message for _, r in replies if not r.ok] == ["This plot already has an owner."]
    money = f"SELECT money FROM characters WHERE name = '{loser.name}'"
    assert server.query("characters", money) == [("1000000",)]
    deeds = f"SELECT item_guid FROM mod_land_deed WHERE plot_id = {plot.id}"
    wait.until(lambda: len(server.query("characters", deeds)) == 1, message="one deed record")


def test_bought_plot_is_listed_as_sold(make_player, make_plot):
    plot = make_plot()
    first, second = buyers(make_player)

    assert first.nova("BUY", plot.id).ok

    listed = {int(record[0]): record for record in second.nova("PLOTS").records}
    assert listed[plot.id][3:5] == ["1", "0"]    # sold, not mine
