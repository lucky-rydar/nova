"""The main window of the addon as a Game Master sees it.

- test_gm_sees_every_button: /nova shows Plots, Plot editor and Items, all enabled.
- test_buttons_open_their_windows: each button closes the main window and opens its own window.
"""
from framework.wait import until


def test_gm_sees_every_button(game):
    game.slash("/nova")

    for text in ("Plots", "Plot editor", "Items"):
        assert game.widget("NovaMainWindow", text).enabled(), text


def test_buttons_open_their_windows(game):
    # The editor comes last: it opens the full screen map, which hides the chat line.
    for button, window in (("Plots", "NovaRegistryFrame"), ("Items", "NovaAdminFrame"),
                           ("Plot editor", "NovaEditor")):
        game.slash("/nova")
        game.widget("NovaMainWindow", button).click()

        game.widget(window)
        assert game.lua("return NovaMainWindow:IsShown() and 1 or 0") == "0", button
        game.press("Escape")
        until(lambda: game.lua(f"return {window}:IsVisible() and 1 or 0") == "0", message=f"{window} to close")
