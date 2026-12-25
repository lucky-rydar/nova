#!/usr/bin/env python3
"""Minimal headless WoW 3.3.5a (12340) client for smoke-testing a local AzerothCore server.

The wire layer of framework.player, also usable by hand: python3 tests/framework/protocol.py --help.
Protocol details mirror this AzerothCore tree: AuthSession.cpp, SRP6.cpp, WorldSocket.cpp,
AuthCrypt.cpp, GossipDef.cpp, QueryHandler.cpp. Standard library only.
"""
import argparse
import hashlib
import hmac
import os
import select
import socket
import struct
import sys
import time
import zlib

BUILD = 12340

# World opcodes (Protocol/Opcodes.h)
CMSG_CHAR_CREATE, CMSG_CHAR_ENUM, SMSG_CHAR_CREATE, SMSG_CHAR_ENUM = 0x036, 0x037, 0x03A, 0x03B
CMSG_PLAYER_LOGIN, SMSG_NEW_WORLD, SMSG_CHARACTER_LOGIN_FAILED = 0x03D, 0x03E, 0x041
CMSG_QUEST_QUERY, SMSG_QUEST_QUERY_RESPONSE = 0x05C, 0x05D
CMSG_MESSAGECHAT, SMSG_MESSAGECHAT, SMSG_GM_MESSAGECHAT = 0x095, 0x096, 0x3B3
SMSG_UPDATE_OBJECT, SMSG_COMPRESSED_UPDATE_OBJECT = 0x0A9, 0x1F6
MSG_MOVE_TELEPORT_ACK, MSG_MOVE_WORLDPORT_ACK = 0x0C7, 0x0DC
CMSG_GOSSIP_HELLO, CMSG_GOSSIP_SELECT_OPTION = 0x17B, 0x17C
SMSG_GOSSIP_MESSAGE, SMSG_GOSSIP_COMPLETE = 0x17D, 0x17E
CMSG_PING, CMSG_QUEST_POI_QUERY, SMSG_QUEST_POI_QUERY_RESPONSE = 0x1DC, 0x1E3, 0x1E4
SMSG_AUTH_CHALLENGE, CMSG_AUTH_SESSION, SMSG_AUTH_RESPONSE = 0x1EC, 0x1ED, 0x1EE
SMSG_LOGIN_VERIFY_WORLD, SMSG_TIME_SYNC_REQ, CMSG_TIME_SYNC_RESP = 0x236, 0x390, 0x391
CMSG_KEEP_ALIVE = 0x407

AUTH_OK, AUTH_WAIT_QUEUE, CHAR_CREATE_SUCCESS = 0x0C, 0x1B, 0x2F
CHAT_MSG_SYSTEM, CHAT_MSG_SAY, LANG_COMMON = 0, 1, 7
HIGH_CREATURE, HIGH_GAMEOBJECT, HIGH_VEHICLE = 0xF130, 0xF110, 0xF150


class ClientError(Exception):
    pass


# --- SRP6 (client side of common/Cryptography/Authentication/SRP6.cpp) ---

def sha1(*parts):
    return hashlib.sha1(b"".join(parts)).digest()


def le_int(data):
    return int.from_bytes(data, "little")


def le32(n):
    return n.to_bytes(32, "little")


def interleave(s):
    p = 0
    while p < 32 and not s[p]:
        p += 1
    p = (p + (p & 1)) // 2
    h0, h1 = sha1(s[0::2][p:]), sha1(s[1::2][p:])
    return bytes(b for pair in zip(h0, h1) for b in pair)


def srp_proof(user, password, salt, b_pub, g, n_bytes, a=None):
    """Returns (A, M1, K). user/password are upper-cased like account creation does."""
    user, password = user.upper().encode(), password.upper().encode()
    n, gi = le_int(n_bytes), le_int(g)
    a = a or le_int(os.urandom(19))
    a_pub = le32(pow(gi, a, n))
    u = le_int(sha1(a_pub, b_pub))
    x = le_int(sha1(salt, sha1(user, b":", password)))
    s = le32(pow((le_int(b_pub) - 3 * pow(gi, x, n)) % n, a + u * x, n))
    key = interleave(s)
    ng = bytes(i ^ j for i, j in zip(sha1(n_bytes), sha1(g)))
    return a_pub, sha1(ng, sha1(user), salt, a_pub, b_pub, key), key


class ARC4:
    def __init__(self, key, drop=1024):
        self.s, self.i, self.j = list(range(256)), 0, 0
        j = 0
        for i in range(256):
            j = (j + self.s[i] + key[i % len(key)]) & 255
            self.s[i], self.s[j] = self.s[j], self.s[i]
        self.crypt(bytes(drop))

    def crypt(self, data):
        s, i, j, out = self.s, self.i, self.j, bytearray()
        for c in data:
            i = (i + 1) & 255
            j = (j + s[i]) & 255
            s[i], s[j] = s[j], s[i]
            out.append(c ^ s[(s[i] + s[j]) & 255])
        self.i, self.j = i, j
        return bytes(out)


# HMAC keys from AuthCrypt.cpp: first for server->client, second for client->server.
SERVER_SEND_KEY = bytes.fromhex("CC98AE04E897EACA12DDC09342915357")
SERVER_RECV_KEY = bytes.fromhex("C2B3723CC6AED9B5343C53EE2F4367CE")


class Reader:
    def __init__(self, data):
        self.d, self.p = data, 0

    def take(self, n):
        if self.p + n > len(self.d):
            raise ClientError("packet too short")
        self.p += n
        return self.d[self.p - n:self.p]

    def get(self, fmt):
        v = struct.unpack("<" + fmt, self.take(struct.calcsize("<" + fmt)))
        return v[0] if len(v) == 1 else v

    def cstr(self):
        end = self.d.index(b"\0", self.p)
        return self.take(end - self.p + 1)[:-1].decode("utf-8", "replace")

    def packed_guid(self):
        mask = self.get("B")
        return sum(self.get("B") << (8 * i) for i in range(8) if mask & (1 << i))


def find_guids(data, entry, high):
    """Heuristic scan of an update packet for GUIDs (raw or packed) of the given entry."""
    def match(g):
        return g >> 48 == high and (g >> 24) & 0xFFFFFF == entry and g & 0xFFFFFF

    found, i = [], 0
    while i < len(data):
        mask = data[i]
        if mask & 0xC0 == 0xC0:  # packed form: both high-type bytes are non-zero
            idx = [b for b in range(8) if mask & (1 << b)]
            vals = data[i + 1:i + 1 + len(idx)]
            if len(vals) == len(idx) and 0 not in vals:
                g = sum(v << (8 * b) for b, v in zip(idx, vals))
                if match(g):  # packed wins: its bytes can also look like a shifted raw GUID
                    found.append(g)
                    i += 1 + len(idx)
                    continue
        if i + 8 <= len(data) and match(le_int(data[i:i + 8])):
            found.append(le_int(data[i:i + 8]))
        i += 1
    return found


class WowClient:
    def __init__(self, user, password, host="127.0.0.1", auth_port=3724, timeout=15.0, verbose=False):
        self.user, self.password = user.upper(), password
        self.host, self.auth_port, self.timeout, self.verbose = host, auth_port, timeout, verbose
        self.sock = None
        self.buf = b""
        self.enc = self.dec = None
        self.header = b""           # decrypted bytes of the current server header
        self.session_key = None
        self.messages = []          # system chat lines
        self.updates = []           # raw (decompressed) SMSG_UPDATE_OBJECT payloads
        self.position = None        # (map, x, y, z, o)
        self.gossip = None          # last parsed SMSG_GOSSIP_MESSAGE
        self.in_world = False
        self.guid = 0               # of the character in the world
        self.start = time.monotonic()
        self.last_ping, self.ping_seq = self.start, 0

    # --- auth server ---

    def _recv_exact(self, sock, n):
        data = b""
        while len(data) < n:
            chunk = sock.recv(n - len(data))
            if not chunk:
                raise ClientError("auth server closed the connection")
            data += chunk
        return data

    def login_auth(self):
        """SRP6 login, returns the realm list as dicts."""
        with socket.create_connection((self.host, self.auth_port), self.timeout) as s:
            name = self.user.encode()
            body = (b"WoW\0" + struct.pack("<3BH", 3, 3, 5, BUILD) + b"68x\0niW\0SUne"
                    + struct.pack("<I4sB", 0, socket.inet_aton("127.0.0.1"), len(name)) + name)
            s.sendall(struct.pack("<BBH", 0x00, 8, len(body)) + body)
            _, _, result = self._recv_exact(s, 3)
            if result:
                raise ClientError(f"logon challenge failed, code 0x{result:02x}")
            b_pub = self._recv_exact(s, 32)
            g = self._recv_exact(s, self._recv_exact(s, 1)[0])
            n = self._recv_exact(s, self._recv_exact(s, 1)[0])
            salt = self._recv_exact(s, 32)
            self._recv_exact(s, 16)  # version challenge
            if self._recv_exact(s, 1)[0]:
                raise ClientError("account needs a token/PIN, not supported")
            a_pub, m1, key = srp_proof(self.user, self.password, salt, b_pub, g, n)
            s.sendall(b"\x01" + a_pub + m1 + bytes(20) + b"\0\0")
            _, error = self._recv_exact(s, 2)
            if error:
                raise ClientError(f"logon proof failed, code 0x{error:02x} (wrong password?)")
            proof = self._recv_exact(s, 30)
            if proof[:20] != sha1(a_pub, m1, key):
                raise ClientError("server M2 mismatch")
            self.session_key = key

            s.sendall(b"\x10" + bytes(4))
            _, size = struct.unpack("<BH", self._recv_exact(s, 3))
            r = Reader(self._recv_exact(s, size))
            r.get("I")
            realms = []
            for _ in range(r.get("H")):
                _type, _lock, flags = r.get("3B")
                realm = {"name": r.cstr(), "address": r.cstr(), "flags": flags}
                _pop, realm["chars"], _tz, realm["id"] = r.get("fBBB")
                if flags & 0x04:
                    r.take(5)
                realms.append(realm)
            return realms

    # --- world transport ---

    def send(self, opcode, data=b""):
        header = struct.pack(">H", len(data) + 4) + struct.pack("<I", opcode)
        if self.enc:
            header = self.enc.crypt(header)
        self.sock.sendall(header + data)

    def _parse_packet(self):
        """Pops one packet from the buffer, or returns None if incomplete."""
        # The header is decrypted exactly once, as its bytes are consumed (ARC4 is a stream).
        while True:
            need = 5 if self.header and self.header[0] & 0x80 else 4  # large packets: 3-byte size
            have = len(self.header)
            if have >= need:
                break
            chunk = self.buf[:(need if have else 4) - have]
            if not chunk:
                return None
            self.buf = self.buf[len(chunk):]
            self.header += self.dec.crypt(chunk) if self.dec else chunk
        h = self.header
        if h[0] & 0x80:
            h = bytes([h[0] & 0x7F]) + h[1:]
        size = int.from_bytes(h[:-2], "big")  # includes the 2 opcode bytes
        if len(self.buf) < size - 2:
            return None
        payload, self.buf, self.header = self.buf[:size - 2], self.buf[size - 2:], b""
        return int.from_bytes(h[-2:], "little"), payload

    def recv_packet(self, timeout):
        """Next packet (after automatic handling) or None on timeout."""
        end = time.monotonic() + timeout
        while True:
            self._keepalive()
            packet = self._parse_packet()
            if packet:
                self._handle(*packet)
                return packet
            left = end - time.monotonic()
            if left <= 0:
                return None
            if select.select([self.sock], [], [], min(left, 1.0))[0]:
                chunk = self.sock.recv(65536)
                if not chunk:
                    raise ClientError("world server closed the connection")
                self.buf += chunk

    def wait_for(self, *opcodes, timeout=None):
        end = time.monotonic() + (timeout or self.timeout)
        while time.monotonic() < end:
            packet = self.recv_packet(max(0.0, end - time.monotonic()))
            if packet and packet[0] in opcodes:
                return packet
        raise ClientError("timeout waiting for " + "/".join(f"0x{o:03x}" for o in opcodes))

    def pump(self, seconds):
        """Keep the session alive and collect traffic for the given time."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.recv_packet(end - time.monotonic())

    def _ticks(self):
        return int((time.monotonic() - self.start) * 1000) & 0xFFFFFFFF

    def _keepalive(self):
        # Pings closer than 27 s apart count as over-speed (WorldSocket::HandlePing).
        if self.in_world and time.monotonic() - self.last_ping >= 30:
            self.last_ping = time.monotonic()
            self.ping_seq += 1
            self.send(CMSG_PING, struct.pack("<II", self.ping_seq, 1))
            self.send(CMSG_KEEP_ALIVE)

    def _handle(self, opcode, data):
        r = Reader(data)
        if self.verbose:
            print(f"  <- 0x{opcode:03x} ({len(data)} bytes)", file=sys.stderr)
        if opcode == SMSG_TIME_SYNC_REQ:
            self.send(CMSG_TIME_SYNC_RESP, struct.pack("<II", r.get("I"), self._ticks()))
        elif opcode in (SMSG_MESSAGECHAT, SMSG_GM_MESSAGECHAT):
            kind, _lang, _sender, _flags = r.get("BiQI")
            if kind == CHAT_MSG_SYSTEM:
                if opcode == SMSG_GM_MESSAGECHAT:
                    r.take(r.get("I"))
                r.get("Q")
                self.messages.append(r.take(r.get("I"))[:-1].decode("utf-8", "replace"))
        elif opcode == SMSG_UPDATE_OBJECT:
            self.updates.append(data)
        elif opcode == SMSG_COMPRESSED_UPDATE_OBJECT:
            self.updates.append(zlib.decompress(data[4:]))
        elif opcode == MSG_MOVE_TELEPORT_ACK:  # near teleport: acknowledge it
            guid_len = 1 + bin(data[0]).count("1")
            counter = struct.unpack_from("<I", data, guid_len)[0]
            self.send(MSG_MOVE_TELEPORT_ACK, data[:guid_len] + struct.pack("<II", counter, self._ticks()))
            r.packed_guid()
            r.take(4 + 4 + 2 + 4)  # counter, move flags, extra flags, time
            self.position = (self.position[0] if self.position else None, *r.get("4f"))
        elif opcode == SMSG_NEW_WORLD:  # far teleport
            self.position = r.get("I4f")
            self.updates.clear()
            self.send(MSG_MOVE_WORLDPORT_ACK)
        elif opcode == SMSG_GOSSIP_MESSAGE:
            self.gossip = self._parse_gossip(r)
        elif opcode == SMSG_GOSSIP_COMPLETE:
            self.gossip = {"closed": True, "options": [], "quests": []}

    # --- world session ---

    def connect_world(self, realm):
        host, port = realm["address"].rsplit(":", 1)
        self.sock = socket.create_connection((host, int(port)), self.timeout)
        _, data = self.wait_for(SMSG_AUTH_CHALLENGE)
        server_seed = data[4:8]
        seed = os.urandom(4)
        name = self.user.encode()
        digest = sha1(name, bytes(4), seed, server_seed, self.session_key)
        # Addon block: uint32 uncompressed size 0 is accepted by AddonMgr::ParseAddonsInfo.
        self.send(CMSG_AUTH_SESSION, struct.pack("<II", BUILD, 0) + name + b"\0" + struct.pack("<I", 0) + seed
                  + struct.pack("<IIIQ", 0, 0, realm["id"], 0) + digest + struct.pack("<I", 0))
        # Everything after CMSG_AUTH_SESSION is header-encrypted in both directions.
        self.enc = ARC4(hmac.new(SERVER_RECV_KEY, self.session_key, "sha1").digest())
        self.dec = ARC4(hmac.new(SERVER_SEND_KEY, self.session_key, "sha1").digest())
        while True:
            code = self.wait_for(SMSG_AUTH_RESPONSE, timeout=120)[1][0]
            if code == AUTH_OK:
                return
            if code != AUTH_WAIT_QUEUE:
                raise ClientError(f"world auth failed, code 0x{code:02x}")

    def characters(self):
        self.send(CMSG_CHAR_ENUM)
        r = Reader(self.wait_for(SMSG_CHAR_ENUM)[1])
        result = []
        for _ in range(r.get("B")):
            char = {"guid": r.get("Q"), "name": r.cstr()}
            char["race"], char["class"], char["gender"] = r.get("3B")
            r.take(5)
            char["level"], char["zone"], char["map"] = r.get("BII")
            char["position"] = r.get("3f")
            # guild, flags, customize, first login, pet (3), 23 equipment slots
            r.take(4 + 4 + 4 + 1 + 12 + 23 * 9)
            result.append(char)
        return result

    def create_character(self, name):
        """Human male warrior."""
        self.send(CMSG_CHAR_CREATE, name.encode() + b"\0" + struct.pack("<9B", 1, 1, 0, 0, 0, 0, 0, 0, 0))
        code = self.wait_for(SMSG_CHAR_CREATE)[1][0]
        if code != CHAR_CREATE_SUCCESS:
            raise ClientError(f"character creation failed, code 0x{code:02x}")

    def enter_world(self, name=None, settle=3.0):
        """Log in the named character (or the first one), creating a warrior if needed."""
        chars = self.characters()
        wanted = [c for c in chars if not name or c["name"].lower() == name.lower()]
        if not wanted:
            if chars and not name:
                raise ClientError("no usable character")
            new = name or "Smoke" + "".join(chr(ord("a") + b % 26) for b in sha1(self.user.encode())[:5])
            self.create_character(new.capitalize())
            wanted = [c for c in self.characters() if c["name"].lower() == new.lower()]
        self.send(CMSG_PLAYER_LOGIN, struct.pack("<Q", wanted[0]["guid"]))
        opcode, data = self.wait_for(SMSG_LOGIN_VERIFY_WORLD, SMSG_CHARACTER_LOGIN_FAILED, timeout=60)
        if opcode == SMSG_CHARACTER_LOGIN_FAILED:
            raise ClientError(f"character login failed, code 0x{data[0]:02x}")
        self.position = Reader(data).get("I4f")
        self.in_world, self.guid = True, wanted[0]["guid"]
        self.pump(settle)  # initial object updates and MOTD
        return wanted[0]["name"]

    def connect(self, char=None):
        realms = self.login_auth()
        if not realms:
            raise ClientError("empty realm list")
        self.connect_world(realms[0])
        return self.enter_world(char)

    def close(self):
        if self.sock:
            self.sock.close()
            self.sock, self.in_world = None, False

    # --- actions ---

    def send_chat(self, text, wait=1.5):
        """SAY (so dot-commands work); returns system messages received afterwards."""
        first = len(self.messages)
        self.send(CMSG_MESSAGECHAT, struct.pack("<II", CHAT_MSG_SAY, LANG_COMMON) + text.encode() + b"\0")
        self.pump(wait)
        return self.messages[first:]

    def query_quest_poi(self, quest_ids):
        """{quest_id: [poi, ...]}. The server returns no POIs for quests not in the quest log."""
        self.send(CMSG_QUEST_POI_QUERY, struct.pack(f"<{len(quest_ids) + 1}I", len(quest_ids), *quest_ids))
        r = Reader(self.wait_for(SMSG_QUEST_POI_QUERY_RESPONSE)[1])
        result = {}
        for _ in range(r.get("I")):
            quest, count = r.get("II")
            pois = result[quest] = []
            for _ in range(count):
                keys = ("id", "objective", "map", "world_map_area", "floor", "unk3", "unk4")
                poi = dict(zip(keys, r.get("IiIIIII")))
                poi["points"] = [r.get("ii") for _ in range(r.get("I"))]
                pois.append(poi)
        return result

    def query_quest(self, quest_id):
        """Quest title, or None if the server has no such quest (no reply)."""
        self.send(CMSG_QUEST_QUERY, struct.pack("<I", quest_id))
        try:
            r = Reader(self.wait_for(SMSG_QUEST_QUERY_RESPONSE, timeout=3)[1])
        except ClientError:
            return None
        r.take(65 * 4)  # fixed fields before the title (SendQuestQueryResponse)
        return r.cstr()

    def find_guids(self, entry, gameobject=False):
        highs = (HIGH_GAMEOBJECT,) if gameobject else (HIGH_CREATURE, HIGH_VEHICLE)
        found = {}
        for data in self.updates:
            for high in highs:
                found.update(dict.fromkeys(find_guids(data, entry, high)))
        return list(found)

    @staticmethod
    def _parse_gossip(r):
        guid, menu_id, text_id = r.get("QII")
        gossip = {"guid": guid, "menu_id": menu_id, "text_id": text_id, "options": [], "quests": []}
        for _ in range(r.get("I")):
            index, icon, coded, money = r.get("IBBI")
            gossip["options"].append((index, r.cstr()))
            r.cstr()  # box message
        for _ in range(r.get("I")):
            quest = r.get("IIiIB")[0]
            gossip["quests"].append((quest, r.cstr()))
        return gossip

    def gossip_hello(self, guid):
        """Returns the parsed menu; menu["options"] is a list of (index, text). Needs to be in NPC range."""
        self.gossip = None
        self.send(CMSG_GOSSIP_HELLO, struct.pack("<Q", guid))
        self.wait_for(SMSG_GOSSIP_MESSAGE, SMSG_GOSSIP_COMPLETE)
        return self.gossip

    def gossip_select(self, guid, menu_id, index, code=None):
        """Returns the next menu, a closed marker, or None if the server sent neither."""
        self.gossip = None
        data = struct.pack("<QII", guid, menu_id, index)
        if code is not None:
            data += code.encode() + b"\0"
        self.send(CMSG_GOSSIP_SELECT_OPTION, data)
        self.pump(1.5)
        return self.gossip


def selftest():
    """Offline checks: SRP6 against a re-implementation of the server math, ARC4, GUID scan."""
    n = bytes.fromhex("894B645E89E1535BBDAD5B8B290650530801B18EBFBF5E8FAB3C82872A3E9BB7")[::-1]
    g, ni = b"\x07", le_int(n)
    for _ in range(300):  # enough rounds to hit the leading-zero cases of interleave
        salt, b = os.urandom(32), le_int(os.urandom(32))
        v = pow(7, le_int(sha1(salt, sha1(b"BOB:SECRET"))), ni)
        b_pub = le32((pow(7, b, ni) + v * 3) % ni)
        a_pub, m1, key = srp_proof("bob", "secret", salt, b_pub, g, n)
        u = le_int(sha1(a_pub, b_pub))
        server_key = interleave(le32(pow(le_int(a_pub) * pow(v, u, ni), b, ni)))
        ng = bytes(i ^ j for i, j in zip(sha1(n), sha1(g)))
        assert server_key == key and sha1(ng, sha1(b"BOB"), salt, a_pub, b_pub, server_key) == m1
    assert ARC4(b"Key", drop=0).crypt(b"Plaintext").hex() == "bbf316e8d940af0ad3"
    guid = (HIGH_CREATURE << 48) | (900000 << 24) | 0x1234
    idx = [i for i in range(8) if (guid >> (8 * i)) & 0xFF]
    packed = bytes([sum(1 << i for i in idx)] + [(guid >> (8 * i)) & 0xFF for i in idx])
    for blob in (struct.pack("<Q", guid), packed):
        assert set(find_guids(b"\x02\x00" + blob + b"\x03", 900000, HIGH_CREATURE)) == {guid}
    # Server framing (ServerPktHeader.h), encrypted, delivered one byte at a time.
    stream, enc = b"", ARC4(b"k")
    for size in (0, 7, 0x7FFE, 0x9000):
        total = size + 2
        large = total > 0x7FFF
        head = (total | 0x800000).to_bytes(3, "big") if large else total.to_bytes(2, "big")
        stream += enc.crypt(head + struct.pack("<H", 0x96)) + bytes(size)
    client = WowClient("a", "b")
    client.dec, got = ARC4(b"k"), []
    for byte in stream:
        client.buf += bytes([byte])
        packet = client._parse_packet()
        if packet:
            got.append((packet[0], len(packet[1])))
    assert got == [(0x96, 0), (0x96, 7), (0x96, 0x7FFE), (0x96, 0x9000)], got
    print("selftest OK")


def print_menu(menu):
    if not menu:
        print("  (no gossip reply)")
    elif menu.get("closed"):
        print("  (gossip closed)")
    else:
        print(f"  menu {menu['menu_id']} text {menu['text_id']}")
        for index, text in menu["options"]:
            print(f"    [{index}] {text}")
        for quest, title in menu["quests"]:
            print(f"    quest {quest}: {title}")


def main():
    p = argparse.ArgumentParser(description="Headless 3.3.5a smoke-test client")
    p.add_argument("--user")
    p.add_argument("--password")
    p.add_argument("--char")
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--cmd", action="append", default=[], help="chat line or .command (repeatable, run first)")
    p.add_argument("--wait", type=float, default=1.5, help="seconds to collect replies per command")
    p.add_argument("--poi", help="comma-separated quest ids")
    p.add_argument("--quest", help="comma-separated quest ids to fetch titles for")
    p.add_argument("--gossip-entry", type=int, help="creature entry to talk to")
    p.add_argument("--go-entry", type=int, help="list visible gameobject GUIDs of this entry")
    p.add_argument("--select", type=int, action="append", default=[], help="gossip option index (repeatable)")
    p.add_argument("--code", help="text for coded (input box) gossip options")
    p.add_argument("--stay", type=float, default=0, help="keep the session alive N seconds at the end")
    p.add_argument("--verbose", action="store_true")
    p.add_argument("--selftest", action="store_true")
    args = p.parse_args()
    if args.selftest:
        return selftest()
    if not args.user or not args.password:
        p.error("--user and --password are required")

    client = WowClient(args.user, args.password, host=args.host, verbose=args.verbose)
    try:
        print(f"in world as {client.connect(args.char)} at map/x/y/z/o {client.position}")
        for line in client.messages:
            print("  " + line)
        for cmd in args.cmd:
            print(f"> {cmd}")
            for line in client.send_chat(cmd, args.wait):
                print("  " + line)
        if args.quest:
            for q in args.quest.split(","):
                print(f"quest {q}: {client.query_quest(int(q))!r}")
        if args.poi:
            for quest, pois in client.query_quest_poi([int(q) for q in args.poi.split(",")]).items():
                print(f"quest {quest}: {len(pois)} POI(s)")
                for poi in pois:
                    print(f"  {poi}")
        if args.go_entry:
            found = client.find_guids(args.go_entry, gameobject=True)
            print(f"gameobject {args.go_entry}: {[hex(g) for g in found] or 'not seen'}")
        if args.gossip_entry:
            guids = client.find_guids(args.gossip_entry)
            if not guids:
                raise ClientError(f"creature {args.gossip_entry} not seen in any object update")
            print(f"creature {args.gossip_entry}: {[hex(g) for g in guids]}")
            menu = client.gossip_hello(guids[-1])
            print_menu(menu)
            for index in args.select:
                coded = args.code if index == args.select[-1] else None
                first = len(client.messages)
                menu = client.gossip_select(guids[-1], menu["menu_id"], index, coded)
                print(f"> select {index}")
                for line in client.messages[first:]:
                    print("  " + line)
                print_menu(menu)
                if not menu or menu.get("closed"):
                    break
        client.pump(args.stay)
    except (ClientError, OSError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    finally:
        client.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
