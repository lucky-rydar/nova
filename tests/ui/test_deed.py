"""The deed of a plot, from the Game Master's hand to the manage window.

- test_deed_from_bag_opens_manage_window: a given deed lands in the bags and right click opens its window.
"""
from framework.wait import until

# Deeds of plots that earlier tests deleted stay in the bags, and a new plot reuses their item id.
# The client also keeps the first name it saw for an id, so the deed is found by id, not by name.
THROW_AWAY_DEEDS = """
    local count = 0
    for bag = 0, NUM_BAG_SLOTS do
        for slot = 1, GetContainerNumSlots(bag) do
            local link = GetContainerItemLink(bag, slot)
            if link and link:find('Deed') then
                PickupContainerItem(bag, slot)
                DeleteCursorItem()
                count = count + 1
            end
        end
    end
    return count
"""


def deed_item(server, plot_id):
    rows = until(lambda: server.query("characters", "SELECT i.itemEntry FROM mod_land_deed d JOIN item_instance i "
                                      f"ON i.guid = d.item_guid WHERE d.plot_id = {plot_id}"),
                 message="the deed of the plot")
    return int(rows[0][0])


def test_deed_from_bag_opens_manage_window(game, server, make_plot):
    plot = make_plot()
    until(lambda: game.lua(THROW_AWAY_DEEDS) == "0", message="old deeds to leave the bags")
    game.slash("/nova")
    game.widget("NovaMainWindow", "Items").click()
    game.widget("NovaAdminFrame", "Give deed").click()
    game.widget("NovaAdminFrame", plot.name).widget("Give").click()

    game.bag_item(deed_item(server, plot.id)).click("right")

    manage = game.widget("NovaManageFrame")
    until(lambda: plot.name in manage.texts(), message="the window to show the plot's name")
