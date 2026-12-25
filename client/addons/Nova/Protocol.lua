-- Wire codec of the Nova protocol (v1). Pure Lua 5.1, no WoW API, so it can be tested outside the game.
-- Mirrors mod-land-plots/src/NovaProtocol.h.
local addonName, Nova = ...

local Protocol = {}
Nova.Protocol = Protocol

Protocol.VERSION = 1
Protocol.MAX_CHUNK = 220
Protocol.MAX_CLIENT_PARTS = 64
Protocol.MAX_SERVER_PARTS = 1000
Protocol.TIMEOUT = 30
Protocol.MAX_MSG_ID = 9999

function Protocol.escape(value)
    return (tostring(value):gsub("[%%~%^|%z\1-\31\127-\255]", function(c)
        return string.format("%%%02X", string.byte(c))
    end))
end

function Protocol.unescape(value)
    return (value:gsub("%%(%x%x)", function(hex)
        return string.char(tonumber(hex, 16))
    end))
end

-- Splits on a single plain character and keeps empty pieces.
local function splitOn(text, separator)
    local pieces, start = {}, 1
    while true do
        local at = string.find(text, separator, start, true)
        if not at then
            pieces[#pieces + 1] = string.sub(text, start)
            return pieces
        end
        pieces[#pieces + 1] = string.sub(text, start, at - 1)
        start = at + 1
    end
end

-- records: array of arrays of values -> payload string
function Protocol.encode(records)
    local out = {}
    for i, record in ipairs(records) do
        local fields = {}
        for j = 1, #record do
            fields[j] = Protocol.escape(record[j])
        end
        out[i] = table.concat(fields, "~")
    end
    return table.concat(out, "^")
end

-- payload string -> array of arrays of strings
function Protocol.decode(payload)
    local records = splitOn(payload, "^")
    for i, record in ipairs(records) do
        local fields = splitOn(record, "~")
        for j, field in ipairs(fields) do
            fields[j] = Protocol.unescape(field)
        end
        records[i] = fields
    end
    return records
end

-- payload -> array of frames, or nil if more than maxParts frames would be needed
function Protocol.split(payload, msgId, maxParts)
    local size = Protocol.MAX_CHUNK
    local total = math.max(1, math.ceil(#payload / size))
    if total > (maxParts or Protocol.MAX_CLIENT_PARTS) then
        return nil
    end
    local frames = {}
    for part = 1, total do
        frames[part] = string.format("%d;%d;%d;%d;", Protocol.VERSION, msgId, part, total)
            .. string.sub(payload, (part - 1) * size + 1, part * size)
    end
    return frames
end

-- frame -> msgId, part, total, chunk; nil if malformed or of another version
function Protocol.parseFrame(frame, maxParts)
    local version, msgId, part, total, chunk = string.match(frame, "^(%d+);(%d+);(%d+);(%d+);(.*)$")
    if tonumber(version) ~= Protocol.VERSION then
        return nil
    end
    msgId, part, total = tonumber(msgId), tonumber(part), tonumber(total)
    if msgId > Protocol.MAX_MSG_ID or total < 1 or total > (maxParts or Protocol.MAX_SERVER_PARTS)
        or part < 1 or part > total or #chunk > Protocol.MAX_CHUNK then
        return nil
    end
    return msgId, part, total, chunk
end

local Assembler = {}
Assembler.__index = Assembler

function Protocol.newAssembler(maxParts)
    return setmetatable({ maxParts = maxParts or Protocol.MAX_SERVER_PARTS, pending = {} }, Assembler)
end

-- now: seconds. Returns the whole payload once the last missing frame arrives, otherwise nil.
function Assembler:feed(frame, now)
    for id, message in pairs(self.pending) do
        if now - message.started > Protocol.TIMEOUT then
            self.pending[id] = nil
        end
    end

    local msgId, part, total, chunk = Protocol.parseFrame(frame, self.maxParts)
    if not msgId then
        return nil
    end

    local message = self.pending[msgId]
    if not message or message.total ~= total then
        message = { total = total, count = 0, parts = {}, started = now }
        self.pending[msgId] = message
    end
    if not message.parts[part] then
        message.parts[part] = chunk
        message.count = message.count + 1
    end
    if message.count < total then
        return nil
    end

    self.pending[msgId] = nil
    return table.concat(message.parts)
end
