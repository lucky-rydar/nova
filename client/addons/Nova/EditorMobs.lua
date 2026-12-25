local addonName, Nova = ...

-- Mob spawns of the shown zone, part of the plot editor: the server's own spawn list, drawn under the
-- plot outline so that plots can be laid out around it.

local Geo, Map = Nova.Geo, Nova.Map

local DOT = "Interface\\CHARACTERFRAME\\TempPortraitAlphaMask"

local panel, check, status
local frame
local dots = {}
local cache = {} -- map file -> {spawns, low, high, truncated}, false while requested
local drawn     -- signature of the dots on screen
local current   -- data of the dots on screen

local function active()
    return panel and panel:IsShown() and check:GetChecked()
end

local function parse(extra, records)
    local data, levels = { spawns = {}, truncated = extra and extra[1] == "1" }, {}
    for _, r in ipairs(records) do
        local name, low, high, elite = r[1], tonumber(r[2]), tonumber(r[3]), r[4] == "1"
        for x, y in string.gmatch(r[5] or "", "(%-?%d+) (%-?%d+)") do
            data.spawns[#data.spawns + 1] = { x = tonumber(x), y = tonumber(y), name = name,
                min = low, max = high, elite = elite }
            levels[#levels + 1] = high
        end
    end
    data.low, data.high = Geo.LevelRange(levels)
    return data
end

local function request(file, b)
    cache[file] = false
    Nova:Request("MOBS", { b.map, b.left, b.right, b.top, b.bottom }, function(ok, message, extra, records)
        if ok then
            cache[file] = parse(extra, records)
        else
            cache[file] = nil
            check:SetChecked(false)
            Nova:Print(message)
        end
    end)
end

local function hide()
    for _, dot in ipairs(dots) do dot:Hide() end
    drawn, current = nil, nil
end

local function draw(data, b)
    local unit = Map:PixelSize()
    local used = 0
    for _, spawn in ipairs(data.spawns) do
        local x, y = Map:WorldToOverlay(b, spawn.x, spawn.y)
        if x >= 0 and y >= 0 and x <= Map.root:GetWidth() and y <= Map.root:GetHeight() then
            used = used + 1
            local dot = dots[used]
            if not dot then
                dot = frame:CreateTexture(nil, "ARTWORK")
                dot:SetTexture(DOT)
                dots[used] = dot
            end
            local size = (spawn.elite and 9 or 5) * unit
            dot:SetWidth(size)
            dot:SetHeight(size)
            dot:SetVertexColor(Geo.LevelColor(spawn.max, data.low, data.high))
            dot:ClearAllPoints()
            dot:SetPoint("CENTER", frame, "TOPLEFT", x, -y)
            dot:Show()
        end
    end
    for i = used + 1, #dots do dots[i]:Hide() end
    current = data
    status:SetText(string.format("%d spawns, level %d - %d%s", used, data.low, data.high,
        data.truncated and " (cut off)" or ""))
end

-- The dots have their own frame and are redrawn only when the map changes: the overlay layers redraw
-- on every edit, which would be far too slow for thousands of dots.
local function onUpdate()
    local b, file = Map:Bounds()
    if not active() or not b or GetCurrentMapZone() == 0 then
        if drawn then hide() end
        status:SetText(active() and "Open a zone map to see mobs" or "")
        return
    end
    local data = cache[file]
    if not data then
        if data == nil then request(file, b) end
        hide()
        status:SetText("Loading mobs...")
        return
    end
    frame:SetFrameLevel(WorldMapButton:GetFrameLevel() + 6)
    local signature = string.format("%s:%.4f:%.0f", file, Map.root:GetEffectiveScale(), Map.root:GetWidth())
    if signature ~= drawn then
        draw(data, b)
        drawn = signature
    end
end

local function hover(px, py, b)
    if not current or not active() then return nil end
    local reach = (5 * Map:PixelSize()) ^ 2
    local counts, lines = {}, {}
    for _, spawn in ipairs(current.spawns) do
        local x, y = Map:WorldToOverlay(b, spawn.x, spawn.y)
        if (x - px) ^ 2 + (y - py) ^ 2 <= reach then
            local level = spawn.min == spawn.max and spawn.min or (spawn.min .. "-" .. spawn.max)
            local line = string.format("%s (%s%s)", spawn.name, level, spawn.elite and " elite" or "")
            if not counts[line] then
                counts[line] = 0
                lines[#lines + 1] = line
            end
            counts[line] = counts[line] + 1
        end
    end
    if #lines == 0 then return nil end
    for i, line in ipairs(lines) do
        if counts[line] > 1 then lines[i] = line .. " x" .. counts[line] end
    end
    while #lines > 8 do table.remove(lines) end
    return lines
end

-- Adds the "Show mobs" switch and its status line to the editor panel at the given height.
function Nova:AddMobSwitch(window, y)
    panel = window
    check = CreateFrame("CheckButton", "NovaEditorMobs", window, "UICheckButtonTemplate")
    check:SetWidth(24)
    check:SetHeight(24)
    check:SetPoint("TOPLEFT", window, "TOPLEFT", 14, y)
    _G[check:GetName() .. "Text"]:SetText("Show mobs")

    status = window:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    status:SetPoint("TOPLEFT", window, "TOPLEFT", 16, y - 26)

    frame = CreateFrame("Frame", nil, Map.root)
    frame:SetAllPoints(Map.root)
    CreateFrame("Frame", nil, Map.root):SetScript("OnUpdate", onUpdate)
    Map:AddHover(2, hover)
end
