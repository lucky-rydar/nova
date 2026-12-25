-- Public Lua API of the addon: requests, server pushes, internal events, plot cache, handshake.
local addonName, Nova = ...

_G.Nova = Nova

Nova.VERSION = GetAddOnMetadata(addonName, "Version") or "1.0"
Nova.isGM = false
Nova.ready = false      -- true once the server answered HELLO
Nova.plots = {}

local REQUEST_TIMEOUT = 15
local HELLO_TIMEOUT = 5
local HELLO_ATTEMPTS = 4

function Nova:Print(text)
    DEFAULT_CHAT_FRAME:AddMessage("|cff33ccffNova:|r " .. tostring(text))
end

function Nova:FormatMoney(copper)
    copper = math.floor(tonumber(copper) or 0)
    local gold = math.floor(copper / 10000)
    local silver = math.floor(copper / 100) % 100
    local rest = copper % 100
    local parts = {}
    if gold > 0 then
        parts[#parts + 1] = gold .. "|cffffd700g|r"
    end
    if silver > 0 then
        parts[#parts + 1] = silver .. "|cffc7c7cfs|r"
    end
    if rest > 0 or #parts == 0 then
        parts[#parts + 1] = rest .. "|cffeda55fc|r"
    end
    return table.concat(parts, " ")
end

local function safeCall(fn, ...)
    local ok, err = pcall(fn, ...)
    if not ok then
        geterrorhandler()(err)
    end
end

-- Timers (3.3.5 has no C_Timer)

local timers = {}
local timerFrame = CreateFrame("Frame")

timerFrame:SetScript("OnUpdate", function(_, elapsed)
    local due
    for timer in pairs(timers) do
        timer.left = timer.left - elapsed
        if timer.left <= 0 then
            due = due or {}
            due[#due + 1] = timer
        end
    end
    if due then
        for _, timer in ipairs(due) do
            if timers[timer] then
                timers[timer] = nil
                safeCall(timer.fn)
            end
        end
    end
end)

-- Runs fn once after the delay. Returns a handle for Nova:CancelTimer.
function Nova:After(seconds, fn)
    local timer = { left = seconds, fn = fn }
    timers[timer] = true
    return timer
end

function Nova:CancelTimer(timer)
    if timer then
        timers[timer] = nil
    end
end

-- Internal events

local events = {}

function Nova:OnEvent(name, fn)
    events[name] = events[name] or {}
    table.insert(events[name], fn)
end

function Nova:FireEvent(name, ...)
    for _, fn in ipairs(events[name] or {}) do
        safeCall(fn, ...)
    end
end

-- Requests and pushes

local pending = {}
local pushHandlers = {}
local lastRequestId = 0

local function sendRequest(op, args, callback, timeout)
    lastRequestId = lastRequestId % 1000000 + 1
    local id = lastRequestId

    local record = { op, id }
    for i = 1, args and #args or 0 do
        local value = args[i]
        if type(value) == "boolean" then
            value = value and 1 or 0
        end
        record[i + 2] = value
    end

    local request = { op = op, callback = callback }
    pending[id] = request

    local function fail(message)
        if pending[id] ~= request then
            return
        end
        pending[id] = nil
        if request.callback then
            safeCall(request.callback, false, message, {}, {})
        end
    end

    local sent = Nova.Comm:Send({ record }, function()
        -- The clock starts when the whole request is on the wire.
        if pending[id] == request then
            request.timer = Nova:After(timeout, function() fail("The server did not answer.") end)
        end
    end)
    if not sent then
        Nova:After(0, function() fail("The request is too large.") end)
    end
end

-- callback(ok, message, extra, records); optional
function Nova:Request(op, args, callback)
    sendRequest(op, args, callback, REQUEST_TIMEOUT)
end

-- handler(args, records) for a server push
function Nova:On(op, handler)
    pushHandlers[op] = pushHandlers[op] or {}
    table.insert(pushHandlers[op], handler)
end

local function slice(array, first)
    local out = {}
    for i = first, #array do
        out[#out + 1] = array[i]
    end
    return out
end

Nova.Comm.handler = function(records)
    local head = table.remove(records, 1)
    local op, id = head[1], tonumber(head[2])
    if not id then
        return
    end

    if id == 0 then
        local args = slice(head, 3)
        for _, handler in ipairs(pushHandlers[op] or {}) do
            safeCall(handler, args, records)
        end
        return
    end

    local request = pending[id]
    local status = head[3]
    if not request or request.op ~= op or (status ~= "ok" and status ~= "err") then
        return
    end
    pending[id] = nil
    Nova:CancelTimer(request.timer)
    if request.callback then
        safeCall(request.callback, status == "ok", head[4] or "", slice(head, 5), records)
    end
end

-- Plots

-- "x y,x y,..." -> { {x=,y=}, ... }
function Nova:ParseCorners(text)
    local corners = {}
    for x, y in string.gmatch(text or "", "(%-?[%d%.]+) +(%-?[%d%.]+)") do
        corners[#corners + 1] = { x = tonumber(x), y = tonumber(y) }
    end
    return corners
end

-- { {x=,y=}, ... } -> "x y,x y,..." in whole yards
function Nova:FormatCorners(corners)
    local parts = {}
    for i, corner in ipairs(corners) do
        parts[i] = string.format("%d %d", math.floor(corner.x + 0.5), math.floor(corner.y + 0.5))
    end
    return table.concat(parts, ",")
end

local function parsePlot(record)
    local id = tonumber(record[1])
    if not id then
        return nil
    end
    local signX, signY = tonumber(record[9]), tonumber(record[10])
    return {
        id = id,
        name = record[2] or "",
        map = tonumber(record[3]),
        sold = record[4] == "1",
        mine = record[5] == "1",
        frozen = record[6] == "1",
        price = tonumber(record[7]) or 0,
        corners = Nova:ParseCorners(record[8]),
        sign = signX and signY and { x = signX, y = signY } or nil,
    }
end

local refreshing, refreshAgain = false, false

-- Reloads Nova.plots (the table itself is kept) and fires "PLOTS_CHANGED".
function Nova:RefreshPlots()
    if refreshing then
        refreshAgain = true
        return
    end
    refreshing = true
    Nova:Request("PLOTS", {}, function(ok, message, _, records)
        refreshing = false
        if ok then
            wipe(Nova.plots)
            for _, record in ipairs(records) do
                local plot = parsePlot(record)
                if plot then
                    Nova.plots[plot.id] = plot
                end
            end
            Nova:FireEvent("PLOTS_CHANGED")
        else
            Nova:Print("Could not load the plots: " .. message)
        end
        if refreshAgain then
            refreshAgain = false
            Nova:RefreshPlots()
        end
    end)
end

Nova:On("PLOTS_CHANGED", function() Nova:RefreshPlots() end)

-- Handshake

local greeting = false

local function hello(attempt)
    sendRequest("HELLO", { Nova.VERSION }, function(ok, message, extra)
        if ok then
            greeting = false
            Nova.ready = true
            Nova.isGM = extra[1] == "1"
            Nova:FireEvent("HELLO")
            Nova:RefreshPlots()
        elseif attempt < HELLO_ATTEMPTS and message == "The server did not answer." then
            hello(attempt + 1)
        else
            greeting = false
            Nova:Print("The server does not answer (" .. message .. ") Land plot features are unavailable. "
                .. "Type /nova to try again.")
        end
    end, HELLO_TIMEOUT)
end

-- Starts the handshake unless it is done or already running.
function Nova:Connect()
    if not Nova.ready and not greeting then
        greeting = true
        hello(1)
    end
end

-- Minimap button

local function placeMinimapButton(button)
    local angle = math.rad(NovaDB.minimapAngle or 200)
    button:ClearAllPoints()
    button:SetPoint("CENTER", Minimap, "CENTER", 80 * math.cos(angle), 80 * math.sin(angle))
end

local function followCursor(button)
    local centerX, centerY = Minimap:GetCenter()
    local scale = Minimap:GetEffectiveScale()
    local x, y = GetCursorPosition()
    NovaDB.minimapAngle = math.deg(math.atan2(y / scale - centerY, x / scale - centerX))
    placeMinimapButton(button)
end

local function createMinimapButton()
    local button = CreateFrame("Button", "NovaMinimapButton", Minimap)
    button:SetWidth(31)
    button:SetHeight(31)
    button:SetFrameStrata("MEDIUM")
    button:SetFrameLevel(8)
    button:SetHighlightTexture("Interface\\Minimap\\UI-Minimap-ZoomButton-Highlight")

    local icon = button:CreateTexture(nil, "BACKGROUND")
    icon:SetTexture("Interface\\Icons\\INV_Misc_Map_01")
    icon:SetTexCoord(0.07, 0.93, 0.07, 0.93)
    icon:SetWidth(20)
    icon:SetHeight(20)
    icon:SetPoint("TOPLEFT", 6, -5)

    local border = button:CreateTexture(nil, "OVERLAY")
    border:SetTexture("Interface\\Minimap\\MiniMap-TrackingBorder")
    border:SetWidth(53)
    border:SetHeight(53)
    border:SetPoint("TOPLEFT")

    button:RegisterForDrag("LeftButton")
    button:SetScript("OnDragStart", function(self) self:SetScript("OnUpdate", followCursor) end)
    button:SetScript("OnDragStop", function(self) self:SetScript("OnUpdate", nil) end)
    button:SetScript("OnClick", function() Nova:ToggleMainWindow() end)
    button:SetScript("OnEnter", function(self)
        GameTooltip:SetOwner(self, "ANCHOR_LEFT")
        GameTooltip:AddLine("Nova")
        GameTooltip:AddLine("Click to open. Drag to move.", 1, 1, 1)
        GameTooltip:Show()
    end)
    button:SetScript("OnLeave", function() GameTooltip:Hide() end)

    placeMinimapButton(button)
end

-- Startup

SLASH_NOVA1 = "/nova"
SlashCmdList["NOVA"] = function()
    Nova:Connect()
    Nova:ToggleMainWindow()
end

local startup = CreateFrame("Frame")
startup:RegisterEvent("PLAYER_LOGIN")
startup:SetScript("OnEvent", function()
    NovaDB = NovaDB or {}
    createMinimapButton()
    -- Messages sent in the very first moments after login can be lost.
    Nova:After(1, function() Nova:Connect() end)
end)
