"""Buying land at the Land Registry clerk.

- test_buy_plot_at_clerk: the clerk's window sells a plot for money and says so.
- test_sold_plot_is_shown_as_owned: after the purchase the plot's row reads "Yours" (known bug).
"""
import pytest

from framework.wait import until

CLERK = "Land Registry Clerk"
BESIDE_CLERK = (0, -8925.1, 607.2, 99.6)  # two yards in front of the clerk in Stormwind


def open_registry(game):
    """Targets the clerk and presses a key bound to "interact with target"."""
    game.teleport(*BESIDE_CLERK)

    def targeted():
        game.slash(f"/target {CLERK}")
        return game.lua("return UnitName('target')") == CLERK

    until(targeted, timeout=20, message="the clerk to be targeted")
    game.lua("SetBinding('F12', 'INTERACTTARGET')")
    game.press("F12")
    return game.widget("NovaRegistryFrame")


def buy(game, plot):
    """Buys the plot at the clerk; returns the registry window and the plot's row."""
    game.slash(".modify money 2000000")
    registry = open_registry(game)
    row = registry.widget(plot.name)
    row.widget("Buy").click()
    game.widget("StaticPopup1", "Yes").click()
    return registry, row


def test_buy_plot_at_clerk(game, server, make_plot):
    plot = make_plot()

    registry, _ = buy(game, plot)

    until(lambda: server.query("characters", f"SELECT 1 FROM mod_land_deed WHERE plot_id = {plot.id}"),
          message="the deed of the plot")
    until(lambda: f"You now own {plot.name}" in registry.texts(), message="the window to confirm the purchase")


# Registry.lua redraws its list when the window opens, but not on PLOTS_CHANGED. Remove the mark once fixed.
@pytest.mark.xfail(strict=True, raises=AssertionError, reason="bug: the registry list is not redrawn after buying")
def test_sold_plot_is_shown_as_owned(game, make_plot):
    plot = make_plot()

    _, row = buy(game, plot)

    until(lambda: "Yours" in row.texts(), timeout=5, message="the row to show the plot as yours")
