-- Addon message transport: throttled sending and reassembly of incoming frames.
local addonName, Nova = ...

local Protocol = Nova.Protocol

local Comm = {}
Nova.Comm = Comm

local PREFIX = "NOVA"
local BURST = 20        -- frames per window (the server throttles addon messages at 100/s)
local WINDOW = 0.5

local queue, head, tail = {}, 1, 0
local sentInWindow, windowLeft = 0, 0
local nextMsgId = 0
local assembler = Protocol.newAssembler(Protocol.MAX_SERVER_PARTS)

local frame = CreateFrame("Frame")

local function flush()
    while head <= tail and sentInWindow < BURST do
        local item = queue[head]
        queue[head] = nil
        head = head + 1
        sentInWindow = sentInWindow + 1
        if sentInWindow == 1 then
            windowLeft = WINDOW
        end
        SendAddonMessage(PREFIX, item.text, "WHISPER", (UnitName("player")))
        if item.onSent then
            item.onSent()
        end
    end
end

-- Queues one message. onSent() runs when its last frame has left the queue.
-- Returns false if the message is too large to send.
function Comm:Send(records, onSent)
    local frames = Protocol.split(Protocol.encode(records), nextMsgId, Protocol.MAX_CLIENT_PARTS)
    if not frames then
        return false
    end
    nextMsgId = (nextMsgId + 1) % (Protocol.MAX_MSG_ID + 1)

    for i, text in ipairs(frames) do
        tail = tail + 1
        queue[tail] = { text = text, onSent = i == #frames and onSent or nil }
    end
    flush()
    return true
end

-- Set by Core: handler(records) for every complete incoming message.
Comm.handler = nil

frame:RegisterEvent("CHAT_MSG_ADDON")
frame:SetScript("OnEvent", function(_, _, prefix, text, channel, sender)
    -- The server whispers as the player himself; anything else is another player spoofing it.
    if prefix ~= PREFIX or channel ~= "WHISPER" or sender ~= UnitName("player") then
        return
    end
    local payload = assembler:feed(text, GetTime())
    if payload and Comm.handler then
        Comm.handler(Protocol.decode(payload))
    end
end)

frame:SetScript("OnUpdate", function(_, elapsed)
    if sentInWindow > 0 then
        windowLeft = windowLeft - elapsed
        if windowLeft <= 0 then
            sentInWindow = 0
            flush()
        end
    end
end)
