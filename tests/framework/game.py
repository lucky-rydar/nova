"""The game as a test sees it: Lua, real keyboard and mouse, widgets of the UI and the world map.

Every action waits for the state it needs, so tests do not sleep.
"""
from framework.bridge import Bridge, BridgeTimeout, LuaError
from framework.server import ConsoleError
from framework.wait import until
from framework.wowclient import WowClient

LOGIN_TIMEOUT = 240
CURSOR_TOLERANCE = 0.004  # fraction of the screen


def lua_string(text):
    """A Lua literal of the text."""
    return "'" + "".join(f"\\{byte}" if byte < 32 or byte in b"'\\" or byte > 126 else chr(byte)
                         for byte in str(text).encode()) + "'"


class Widget:
    """A visible frame of the client UI."""

    def __init__(self, game, handle, label):
        self.game, self.handle, self.label = game, handle, label

    def _ask(self, expression):
        return self.game.lua(f"local f = NT.frames[{self.handle}] return {expression}")

    def visible(self):
        return self._ask("f:IsVisible() and 1 or 0") == "1"

    def enabled(self):
        return self._ask("(not f.IsEnabled or f:IsEnabled() == 1) and 1 or 0") == "1"

    def checked(self):
        return self._ask("f:GetChecked() and 1 or 0") == "1"

    def text(self):
        return self._ask("f.GetText and f:GetText() or ''")

    def texts(self):
        """Every visible text inside the widget, one per line."""
        return self.game.lua(f"return NT.texts({self.handle})")

    def widget(self, text, timeout=10):
        """The child showing this text."""
        return self.game._locate(self.handle, text, f"{self.label} / {text!r}", timeout)

    def click(self, button="left"):
        """Waits until the widget is enabled and under the mouse, then clicks with the real mouse."""
        until(lambda: self.visible() and self.enabled(), message=f"{self.label} to be enabled")
        self.game._point(lambda: self.game.lua(f"return NT.center({self.handle})"),
                         f"NT.covered({self.handle})", self.label)
        self.game.client.press(button)


class Map:
    def __init__(self, game):
        self.game = game

    def click(self, x, y, button="left"):
        """Clicks the shown world map at a world position. The plot editor has to be open."""
        label = f"the world map at {x}, {y}"

        def point():
            found = self.game.lua(f"return NT.mapPoint({float(x)}, {float(y)})")
            if not found:
                raise LuaError(f"the shown map does not contain {x}, {y}")
            return found

        self.game._point(point, "NT.overMap()", label)
        self.game.client.press(button)


class Game:
    def __init__(self, server, account, character, client_path, show=False):
        self.server, self.account, self.name = server, account, character
        self.client = WowClient(client_path, show=show)
        self.bridge = Bridge(server, character, self.client.check_alive)
        self.map = Map(self)

    # --- starting ---

    def start(self):
        """Starts the client and logs the character in."""
        self.client.start(f"{self.server.host}:{self.server.auth_port}", self.account.name)
        until(self.client.window, timeout=120, message="the game window")
        self._enter_world()
        self.ready()

    def _enter_world(self):
        """Gets from the login screen into the world.

        Neither screen says whether it accepts input yet, so the step that fits the server's state is
        repeated until the addon answers. account.online tells the screens apart: it is set while a
        world session exists, that is from the character screen on.
        """
        def online():
            name = lua_string(self.account.name)
            return self.server.query("auth", f"SELECT online FROM account WHERE username = {name}") == [("1",)]

        def step():
            if online():
                self.client.key("Return")  # enter the world with the only character
            else:
                # Return closes an error box if there is one; the account name is preset in Config.wtf.
                self.client.key("Return")
                self.client.key("BackSpace", repeat=len(self.account.password) + 4)
                self.client.type_text(self.account.password)
                self.client.key("Return")
            # Long enough for a screen to change: a Return during "Connecting" would cancel it.
            try:
                return until(self._answers, timeout=10, message="the test addon in the world", interval=1)
            except AssertionError:
                return False

        until(lambda: not online(), timeout=120, message="the session that created the character to end")
        until(step, timeout=LOGIN_TIMEOUT, message="the character to enter the world")

    def _answers(self):
        try:
            return self.bridge.run("return 1", timeout=2) == "1"
        except (BridgeTimeout, LuaError):
            return False
        except ConsoleError:  # no message for a character that is not in the world yet
            self.client.check_alive()
            return False

    def ready(self):
        """Waits for the addon's handshake with the server and closes an opened chat line."""
        until(lambda: self.lua("return Nova and Nova.ready and 1 or 0") == "1", timeout=60,
              message="the Nova addon to greet the server")
        if self.lua("return GetCurrentKeyBoardFocus() and 1 or 0") == "1":
            self.client.key("Escape")

    def reload(self):
        """Reloads the UI, so that every window and addon variable starts fresh."""
        # A focused edit box and the full screen map swallow key bindings; Escape closes both.
        blocked = "return (GetCurrentKeyBoardFocus() or WorldMapFrame:IsShown()) and 1 or 0"

        def keys_free():
            if self.lua(blocked) == "0":
                return True
            self.client.key("Escape")
            return False

        until(keys_free, message="the chat line and the world map to close")
        self.lua("NT.stale = true return 1")
        self.client.key("F11")

        def fresh():
            try:
                return self.bridge.run("return NT.stale and 1 or 0", timeout=2) == "0"
            except (BridgeTimeout, LuaError):
                return False

        until(fresh, timeout=90, message="the UI to reload")
        self.ready()

    def close(self):
        self.client.stop()

    # --- acting ---

    def teleport(self, map, x, y, z):
        """Moves the character with the GM command and waits until the server has it there."""
        self.slash(f".go xyz {x} {y} {z} {map}")
        ask = ("Nova:Request('WHERE', {}, function(ok, _, e) NT.where = ok and (e[1] .. ' ' .. e[2] .. ' ' .. e[3]) "
               "end) return NT.where or ''")

        def arrived():
            try:
                where = self.lua(ask, timeout=2).split()
            except BridgeTimeout:  # loading screen
                return False
            return len(where) == 3 and int(where[0]) == map and abs(float(where[1]) - x) < 5 \
                and abs(float(where[2]) - y) < 5

        until(arrived, timeout=60, message=f"the character to arrive at {x}, {y} on map {map}")

    def lua(self, code, timeout=10):
        return self.bridge.run(code, timeout)

    def errors(self):
        """Lua errors and blocked actions since the last reload."""
        text = self.lua("return table.concat(NT.errors, '\\1')")
        return [error for error in text.split("\1") if error]

    def press(self, key):
        """A key by its X name, e.g. "Return", "Escape", "shift+b"."""
        self.client.key(key)

    def type(self, text):
        """Types into whatever has the keyboard focus."""
        self.client.type_text(text)

    def slash(self, line):
        """Types a chat line, "/command" or ".command", and sends it like a player does."""
        is_open = lambda: self.lua("return ChatFrame1EditBox:HasFocus() and 1 or 0") == "1"
        self.client.key("Return")
        until(is_open, message="the chat line to open")
        self.client.type_text(line)
        until(lambda: self.lua("return ChatFrame1EditBox:GetText()") == line,
              message=f"{line!r} to appear in the chat line")
        self.client.key("Return")
        until(lambda: not is_open(), message="the chat line to close")

    def bag_item(self, item, timeout=15):
        """The bag slot holding the item (an item id, or a part of its name); opens the bags."""
        needle = f"item:{item}:" if isinstance(item, int) else item
        find = f"""
            for frame = 1, NUM_CONTAINER_FRAMES do
                local bag = _G['ContainerFrame' .. frame]
                for slot = 1, bag:IsShown() and bag.size or 0 do
                    local button = _G['ContainerFrame' .. frame .. 'Item' .. slot]
                    local link = GetContainerItemLink(bag:GetID(), button:GetID())
                    if link and link:find({lua_string(needle)}, 1, true) then return button:GetName() end
                end
            end
            return ''"""
        if self.lua("return ContainerFrame1:IsShown() and 1 or 0") != "1":
            self.press("shift+b")  # a real key: opening bags from Lua would taint the item buttons
        button = until(lambda: self.lua(find), timeout=timeout, message=f"item {item!r} to be in the bags")
        return self.widget(button)

    def widget(self, window, text=None, timeout=10):
        """Waits for the global frame `window`, or its child showing `text`, to be visible."""
        label = window if text is None else f"{window} / {text!r}"
        return self._locate(lua_string(window), text, label, timeout)

    def _locate(self, root, text, label, timeout):
        wanted = "nil" if text is None else lua_string(text)
        handle = until(lambda: self.lua(f"return NT.locate({root}, {wanted})"), timeout=timeout,
                       message=f"{label} to be visible")
        return Widget(self, int(handle), label)

    def _point(self, position, obstacle, label):
        """Moves the mouse there and waits until the game sees it over the right thing."""
        state = {}

        def arrived():
            target = [float(part) for part in position().split()]
            self.client.move(*target)
            seen, _, over = self.lua(f"return NT.cursor() .. '|' .. {obstacle}").partition("|")
            state["over"] = over
            near = all(abs(a - float(b)) <= CURSOR_TOLERANCE for a, b in zip(target, seen.split()))
            return near and not over

        try:
            until(arrived, message=f"the mouse to reach {label}")
        except AssertionError as error:
            raise AssertionError(f"cannot click {label}: the mouse is over {state.get('over')}") from error

    def screenshot(self, name):
        return self.client.screenshot(name)
