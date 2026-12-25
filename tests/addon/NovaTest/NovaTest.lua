-- Test bridge, the client half of tests/framework/bridge.py and game.py.
-- In:  server message "NT <id> <part> <total> <data>" (UI_INFO_MESSAGE), data = encoded Lua chunk.
-- Out: addon whisper to self "NTR\t<id> <part> <total> <data>", which the server logs; data = encoded
--      "OK <result>" or "ERR <message>".

local CHUNK = 200           -- an addon message is at most 255 bytes
local PER_TICK, TICK = 10, 0.1

NT = { errors = {}, frames = {} }

-- Errors -------------------------------------------------------------------------------------------

local function record(message)
    if #NT.errors < 20 then NT.errors[#NT.errors + 1] = tostring(message) end
end

seterrorhandler(function(message) record(tostring(message) .. "\n" .. debugstack(2, 6, 0)) end)

-- Transport ----------------------------------------------------------------------------------------

local queue = {}

local function encode(text)
    return (text:gsub("[^%w_%.,:;=%(%)%-]", function(c) return string.format("%%%02X", c:byte()) end))
end

local function decode(text)
    return (text:gsub("%%(%x%x)", function(hex) return string.char(tonumber(hex, 16)) end))
end

local function reply(id, text)
    text = encode(text)
    local total = math.max(1, math.ceil(#text / CHUNK))
    for part = 1, total do
        queue[#queue + 1] = id .. " " .. part .. " " .. total .. " " .. text:sub((part - 1) * CHUNK + 1, part * CHUNK)
    end
end

local incoming = {}

local function receive(id, part, total, data)
    local parts = incoming[id] or { count = 0 }
    incoming[id] = parts
    if not parts[part] then
        parts[part] = data
        parts.count = parts.count + 1
    end
    if parts.count < total then return end
    incoming[id] = nil

    local chunk, problem = loadstring(decode(table.concat(parts)), "test")
    local ok, result
    if chunk then ok, result = pcall(chunk) else ok, result = false, problem end
    reply(id, (ok and "OK " or "ERR ") .. tostring(result))
end

local elapsed = 0
CreateFrame("Frame"):SetScript("OnUpdate", function(_, delta)
    elapsed = elapsed + delta
    if elapsed < TICK then return end
    elapsed = 0
    for _ = 1, PER_TICK do
        local text = table.remove(queue, 1)
        if not text then break end
        SendAddonMessage("NTR", text, "WHISPER", (UnitName("player")))
    end
end)

local events = CreateFrame("Frame")
events:RegisterEvent("UI_INFO_MESSAGE")
events:RegisterEvent("ADDON_ACTION_BLOCKED")
events:RegisterEvent("ADDON_ACTION_FORBIDDEN")
events:RegisterEvent("PLAYER_ENTERING_WORLD")
events:SetScript("OnEvent", function(_, event, first, second)
    if event == "UI_INFO_MESSAGE" then
        local id, part, total, data = string.match(first or "", "^NT (%d+) (%d+) (%d+) (.*)$")
        if id then receive(tonumber(id), tonumber(part), tonumber(total), data) end
    elseif event == "PLAYER_ENTERING_WORLD" then
        SetCVar("showTutorials", 0)
        reply(0, "OK ready")
    else
        record(event .. ": " .. tostring(first) .. " " .. tostring(second))
    end
end)

-- ReloadUI() is protected: F11 runs "/reload" as a macro, which a real key press is allowed to do.
local reload = CreateFrame("Button", "NovaTestReload", UIParent, "SecureActionButtonTemplate")
reload:SetAttribute("type", "macro")
reload:SetAttribute("macrotext", "/reload")
SetOverrideBindingClick(reload, true, "F11", "NovaTestReload")

-- The bridge's messages (and the "administrator" line the server adds to each) stay off the screen.
local show = UIErrorsFrame:GetScript("OnEvent")
UIErrorsFrame:SetScript("OnEvent", function(self, event, message, ...)
    if type(message) == "string" and (message:find("^NT %d") or message:find("Message from administrator")) then
        return
    end
    return show(self, event, message, ...)
end)

-- Widgets ------------------------------------------------------------------------------------------

local function hasText(frame, text)
    if frame.GetText and frame:GetText() == text then return true end
    for _, region in ipairs({ frame:GetRegions() }) do
        if region:GetObjectType() == "FontString" and region:IsShown() and region:GetText() == text then
            return true
        end
    end
    return false
end

-- The first visible descendant of root showing exactly this text.
local function find(root, text)
    for _, child in ipairs({ root:GetChildren() }) do
        if child:IsVisible() then
            if hasText(child, text) then return child end
            local found = find(child, text)
            if found then return found end
        end
    end
end

local function keep(frame)
    for handle, known in ipairs(NT.frames) do
        if known == frame then return handle end
    end
    NT.frames[#NT.frames + 1] = frame
    return #NT.frames
end

-- Handle of the visible frame: the global "name" (or the child of it showing "text"), else "".
function NT.locate(root, text)
    local frame = root
    if type(root) == "string" then frame = _G[root] else frame = NT.frames[root] end
    if not frame or not frame:IsVisible() then return "" end
    if text then frame = find(frame, text) end
    if not frame or not frame:GetCenter() then return "" end
    return keep(frame)
end

-- Screen positions are fractions of the screen, origin at the top left.
local function fraction(x, y)
    return string.format("%.5f %.5f", x / GetScreenWidth(), 1 - y / GetScreenHeight())
end

function NT.center(handle)
    local frame = NT.frames[handle]
    local x, y = frame:GetCenter()
    local scale = frame:GetEffectiveScale() / UIParent:GetEffectiveScale()
    return fraction(x * scale, y * scale)
end

function NT.cursor()
    local x, y = GetCursorPosition()
    local scale = UIParent:GetEffectiveScale()
    return fraction(x / scale, y / scale)
end

local function describe(frame)
    if not frame then return "nothing" end
    return frame:GetName() or ("an unnamed " .. frame:GetObjectType())
end

-- "" when the mouse is over the frame or one of its children, otherwise what it is over.
function NT.covered(handle)
    local focus = GetMouseFocus()
    local frame = focus
    while frame do
        if frame == NT.frames[handle] then return "" end
        frame = frame:GetParent()
    end
    return describe(focus)
end

-- Every visible text below the frame, one per line.
function NT.texts(handle)
    local out = {}
    local function walk(frame)
        for _, region in ipairs({ frame:GetRegions() }) do
            if region:GetObjectType() == "FontString" and region:IsShown() and (region:GetText() or "") ~= "" then
                out[#out + 1] = region:GetText()
            end
        end
        for _, child in ipairs({ frame:GetChildren() }) do
            if child:IsVisible() then walk(child) end
        end
    end
    walk(NT.frames[handle])
    return table.concat(out, "\n")
end

-- Screen position of a world position on the shown world map, or "" when the map does not show it.
function NT.mapPoint(x, y)
    local Map = Nova.Map
    local bounds = WorldMapFrame:IsVisible() and Map:Bounds()
    if not bounds then return "" end
    local root = Map.root
    local px, py = Map:WorldToOverlay(bounds, x, y)
    if px < 0 or py < 0 or px > root:GetWidth() or py > root:GetHeight() then return "" end
    local scale = root:GetEffectiveScale() / UIParent:GetEffectiveScale()
    return fraction((root:GetLeft() + px) * scale, (root:GetTop() - py) * scale)
end

-- Whether a click here reaches the plot layer of the map (catcher or handle).
function NT.overMap()
    local focus = GetMouseFocus()
    if focus and focus.novaMap then return "" end
    return describe(focus)
end
