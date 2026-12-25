"""A headless player in the world."""
import struct
from dataclasses import dataclass, field

from framework import nova, protocol, wait

CHAT_MSG_WHISPER, LANG_ADDON = 7, 0xFFFFFFFF
MSG_MOVE_HEARTBEAT = 0x0EE


@dataclass
class Reply:
    ok: bool
    message: str
    extra: list = field(default_factory=list)
    records: list = field(default_factory=list)


class Session(protocol.WowClient):
    """A WowClient that also collects the server's Nova messages."""

    def __init__(self, *args):
        super().__init__(*args)
        self.assembler = nova.Assembler()
        self.replies = {}    # request id -> Reply
        self.pushes = []     # records the server sent on its own, e.g. ["OPEN", "0", "registry"]

    def _handle(self, opcode, data):
        super()._handle(opcode, data)
        if opcode not in (protocol.SMSG_MESSAGECHAT, protocol.SMSG_GM_MESSAGECHAT):
            return
        reader = protocol.Reader(data)
        kind, language, _sender, _flags = reader.get("BiQI")
        if kind != CHAT_MSG_WHISPER or language != -1:
            return
        if opcode == protocol.SMSG_GM_MESSAGECHAT:
            reader.take(reader.get("I"))
        reader.get("Q")
        text = reader.take(reader.get("I"))[:-1].decode()
        records = self.assembler.feed(text.removeprefix(nova.PREFIX)) if text.startswith(nova.PREFIX) else None
        if not records:
            return
        head = records[0]
        if head[1] == "0":
            self.pushes.append(head)
        else:
            self.replies[int(head[1])] = Reply(head[2] == "ok", head[3], head[4:], records[1:])


class Player:
    def __init__(self, server, account, name):
        self.server, self.account, self.name = server, account, name
        self._request = 0
        self._login()

    def _login(self):
        self.session = self.server.session(self.account, Session)
        self.session.enter_world(self.name, settle=0)

    def close(self):
        self.session.close()

    def _receive(self, predicate, message, timeout=10):
        def step():
            self.session.pump(0.05)
            return predicate()

        return wait.until(step, timeout, f"{self.name}: {message}", interval=0)

    # --- the Nova addon protocol ---

    def nova_send(self, op, *args):
        """Sends a request without waiting; returns its id for nova_reply()."""
        self._request += 1
        for frame in nova.frames([[op, self._request, *args]], self._request):
            text = (nova.PREFIX + frame).encode()
            self.session.send(protocol.CMSG_MESSAGECHAT, struct.pack("<II", CHAT_MSG_WHISPER, LANG_ADDON)
                              + self.name.encode() + b"\0" + text + b"\0")
        return self._request

    def nova_reply(self, request):
        return self._receive(lambda: self.session.replies.get(request), f"reply to request {request}")

    def nova(self, op, *args):
        return self.nova_reply(self.nova_send(op, *args))

    def wait_push(self, op):
        """The next message the server sends on its own with this operation."""
        def find():
            return next((p for p in self.session.pushes if p[0] == op), None)

        push = self._receive(find, f"push {op}")
        self.session.pushes.remove(push)
        return push

    # --- actions ---

    def command(self, text):
        """Says a chat line or .command; returns the system messages it caused."""
        first = len(self.session.messages)
        self.session.send(protocol.CMSG_MESSAGECHAT, struct.pack("<II", protocol.CHAT_MSG_SAY, protocol.LANG_COMMON)
                          + text.encode() + b"\0")
        self.nova("HELLO")    # answered after the line is processed
        return self.session.messages[first:]

    def talk_to(self, entry):
        """Right clicks the nearest visible creature of this entry."""
        guid = self._receive(lambda: self.session.find_guids(entry), f"seeing creature {entry}")[-1]
        self.session.gossip_hello(guid)

    def walk(self, x, y, z):
        """Moves the character on its map, staying in the world (an open window stays open)."""
        guid = self.session.guid
        mask = sum(1 << i for i in range(8) if guid >> (8 * i) & 0xFF)
        packed = bytes([mask] + [guid >> (8 * i) & 0xFF for i in range(8) if mask & 1 << i])
        self.session.send(MSG_MOVE_HEARTBEAT, packed + struct.pack("<IHIffffI", 0, 0, self.session._ticks(),
                                                                   x, y, z, 0.0, 0))

    def teleport(self, map, x, y, z):
        """Puts the character anywhere. Logs it out and in again."""
        self._update_offline(f"map = {int(map)}, position_x = {float(x)}, position_y = {float(y)}, "
                             f"position_z = {float(z)}")

    def set_money(self, copper):
        """Logs the character out and in again."""
        self._update_offline(f"money = {int(copper)}")

    def _update_offline(self, assignments):
        def wait_online(flag):
            sql = f"SELECT online FROM characters WHERE name = '{self.name}'"
            state = "online" if flag else "offline"
            wait.until(lambda: self.server.query("characters", sql) == [(str(flag),)], message=f"{self.name} {state}")

        # The server writes in the background, in order. Without seeing the login written first, "offline" could
        # be the state from before it, and the save of the logout would then overwrite the change.
        wait_online(1)
        self.server.console(f"kick {self.name}")
        wait_online(0)
        self.close()
        self.server.query("characters", f"UPDATE characters SET {assignments} WHERE name = '{self.name}'")
        self._login()
