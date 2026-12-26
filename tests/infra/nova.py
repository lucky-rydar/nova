"""Wire format of the Nova addon protocol, see mod-land-plots/src/NovaProtocol.h."""
import re

PREFIX = "NOVA\t"
MAX_CHUNK = 220


def escape(value):
    return "".join(f"%{b:02X}" if b < 32 or b >= 127 or chr(b) in "%~^|" else chr(b) for b in str(value).encode())


def unescape(field):
    raw = re.sub(rb"%([0-9A-F]{2})", lambda m: bytes([int(m[1], 16)]), field.encode())
    return raw.decode("utf-8", "replace")


def frames(records, message_id):
    """The chat messages (without prefix) that carry one request."""
    payload = "^".join("~".join(escape(f) for f in record) for record in records)
    chunks = [payload[i:i + MAX_CHUNK] for i in range(0, len(payload), MAX_CHUNK)] or [""]
    return [f"1;{message_id % 10000};{n};{len(chunks)};{chunk}" for n, chunk in enumerate(chunks, 1)]


class Assembler:
    def __init__(self):
        self.pending = {}

    def feed(self, frame):
        """The records of a message once its last missing frame arrives, otherwise None."""
        _, message_id, part, total, chunk = frame.split(";", 4)
        parts = self.pending.setdefault(message_id, {})
        parts[int(part)] = chunk
        if len(parts) < int(total):
            return None
        payload = "".join(parts[i] for i in sorted(self.pending.pop(message_id)))
        return [[unescape(f) for f in record.split("~")] for record in payload.split("^")]
