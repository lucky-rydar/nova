"""Runs Lua in the game client and returns the result.

The request goes through the server (`.send message`, seen by the NovaTest addon); the addon answers
with an addon whisper to itself, which the server writes to ui-bridge.log.
"""
import random
import re
import time

LOG_NAME = "ui-bridge.log"
CHUNK = 900  # characters of encoded Lua per server message


class LuaError(Exception):
    """The client ran the code and it raised."""


class BridgeTimeout(Exception):
    """The client did not answer."""


def encode(text):
    return re.sub(r"[%|\r\n]", lambda m: f"%{ord(m.group()):02X}", text)


def decode(text):
    raw = re.sub(rb"%([0-9A-Fa-f]{2})", lambda m: bytes([int(m.group(1), 16)]), text.encode())
    return raw.decode("utf-8", "replace")


class Bridge:
    def __init__(self, server, character, check_alive):
        self.server, self.character, self.check_alive = server, character, check_alive
        self.sequence = random.randrange(1, 10**6) * 1000

    def run(self, code, timeout=10.0):
        """Runs a chunk and returns tostring() of its first return value."""
        self.check_alive()
        self.sequence += 1
        request = self.sequence
        log = self.server.log_dir / LOG_NAME
        offset = log.stat().st_size if log.exists() else 0
        data = encode(code)
        pieces = [data[i:i + CHUNK] for i in range(0, len(data), CHUNK)] or [""]
        for number, piece in enumerate(pieces, 1):
            self.server.console(f"send message {self.character} NT {request} {number} {len(pieces)} {piece}")
        status, _, result = self._answer(log, offset, request, timeout, code).partition(" ")
        if status != "OK":
            raise LuaError(f"{result}\nin: {code}")
        return result

    def _answer(self, log, offset, request, timeout, code):
        marker = f"NTR\t{request} "
        parts, buffer, end = {}, b"", time.monotonic() + timeout
        while True:
            if log.exists():
                if log.stat().st_size < offset:  # the server restarted and truncated it
                    offset, buffer = 0, b""
                with log.open("rb") as stream:
                    stream.seek(offset)
                    fresh = stream.read()
                offset += len(fresh)
                *lines, buffer = (buffer + fresh).split(b"\n")
                for line in lines:
                    text = line.decode("utf-8", "replace").rstrip("\r")
                    if marker in text:
                        number, total, data = text.split(marker, 1)[1].split(" ", 2)
                        parts[int(number)] = data
                        if len(parts) == int(total):
                            return decode("".join(parts[i] for i in sorted(parts)))
            if time.monotonic() > end:
                self.check_alive()
                raise BridgeTimeout(f"the game client did not answer within {timeout} s: {code}")
            time.sleep(0.03)
