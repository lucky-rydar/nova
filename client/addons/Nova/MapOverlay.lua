local addonName, Nova = ...

-- Pure geometry (no WoW API, see client/tests/test_geometry.lua). Points are {x=, y=} tables.

local Geo = {}
Nova.Geo = Geo

-- Limits of server/modules/mod-land-plots/src/LandPlotRules.h
Geo.MIN_CORNERS = 3
Geo.MAX_CORNERS = 64
Geo.MIN_EDGE = 3
Geo.MIN_AREA = 100
Geo.MAX_AREA = 250000
Geo.MAX_SIDE = 600
Geo.MAX_PERIMETER = 2400
Geo.MAX_NAME_LENGTH = 60

local EPS = 1e-6

-- b = {left=, right=, top=, bottom=}; fractions run from the top left of the map.
function Geo.WorldToFraction(b, x, y)
    return (b.left - y) / (b.left - b.right), (b.top - x) / (b.top - b.bottom)
end

function Geo.FractionToWorld(b, fx, fy)
    return b.top - fy * (b.top - b.bottom), b.left - fx * (b.left - b.right)
end

-- Color of a mob by level: green for the lowest of the zone, through yellow, to red for the highest.
function Geo.LevelColor(level, low, high)
    local t = 0.5
    if high > low then t = math.min(1, math.max(0, (level - low) / (high - low))) end
    if t < 0.5 then return t * 2, 1, 0 end
    return 1, 2 - t * 2, 0
end

-- The level range that colors a zone; 5% are cut from each end so a few strays do not stretch it.
function Geo.LevelRange(levels)
    if #levels == 0 then return 0, 0 end
    local sorted = {}
    for i, level in ipairs(levels) do sorted[i] = level end
    table.sort(sorted)
    local cut = math.floor(#sorted / 20)
    return sorted[1 + cut], sorted[#sorted - cut]
end

function Geo.Round(v)
    return v >= 0 and math.floor(v + 0.5) or math.ceil(v - 0.5)
end

local function side(a, b, p)
    local cross = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)
    return cross > EPS and 1 or (cross < -EPS and -1 or 0)
end

local function onSegment(p, a, b)
    return side(a, b, p) == 0
        and p.x >= math.min(a.x, b.x) and p.x <= math.max(a.x, b.x)
        and p.y >= math.min(a.y, b.y) and p.y <= math.max(a.y, b.y)
end

function Geo.SegmentsIntersect(a, b, c, d)
    if onSegment(c, a, b) or onSegment(d, a, b) or onSegment(a, c, d) or onSegment(b, c, d) then
        return true
    end
    return side(a, b, c) * side(a, b, d) < 0 and side(c, d, a) * side(c, d, b) < 0
end

-- Even-odd rule, points on the boundary count as inside.
function Geo.Contains(poly, p)
    local n = #poly
    if n < 3 then return false end
    local inside = false
    local j = n
    for i = 1, n do
        local a, b = poly[i], poly[j]
        if onSegment(p, a, b) then return true end
        if (a.y > p.y) ~= (b.y > p.y) and p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x then
            inside = not inside
        end
        j = i
    end
    return inside
end

function Geo.Area(poly)
    local twice, n = 0, #poly
    for i = 1, n do
        local a, b = poly[i], poly[i % n + 1]
        twice = twice + a.x * b.y - b.x * a.y
    end
    return math.abs(twice) / 2
end

local function distance(a, b)
    return math.sqrt((b.x - a.x) ^ 2 + (b.y - a.y) ^ 2)
end
Geo.Distance = distance

function Geo.Perimeter(poly)
    local length, n = 0, #poly
    for i = 1, n do
        length = length + distance(poly[i], poly[i % n + 1])
    end
    return length
end

function Geo.Bounds(poly)
    local minX, minY, maxX, maxY = math.huge, math.huge, -math.huge, -math.huge
    for _, p in ipairs(poly) do
        minX, maxX = math.min(minX, p.x), math.max(maxX, p.x)
        minY, maxY = math.min(minY, p.y), math.max(maxY, p.y)
    end
    return minX, minY, maxX, maxY
end

function Geo.IsSimple(poly)
    local n = #poly
    if n < 3 then return false end
    for i = 1, n do
        local a, b, after = poly[i], poly[i % n + 1], poly[(i + 1) % n + 1]
        if onSegment(after, a, b) or onSegment(a, b, after) then return false end
        for j = i + 2, n do
            if j % n + 1 ~= i and Geo.SegmentsIntersect(a, b, poly[j], poly[j % n + 1]) then
                return false
            end
        end
    end
    return true
end

-- The reason the outline cannot be saved, or nil. Overlap is checked by the server.
function Geo.Validate(poly)
    local n = #poly
    if n < Geo.MIN_CORNERS then return "A plot needs at least 3 points." end
    if n > Geo.MAX_CORNERS then return "A plot can have at most 64 points." end
    for i = 1, n do
        if distance(poly[i], poly[i % n + 1]) < Geo.MIN_EDGE then
            return "Two neighbouring points are closer than 3 yards."
        end
    end
    if not Geo.IsSimple(poly) then return "The boundary crosses or touches itself." end
    local area = Geo.Area(poly)
    if area < Geo.MIN_AREA then return "The plot is too small (at least 100 square yards)." end
    local minX, minY, maxX, maxY = Geo.Bounds(poly)
    if area > Geo.MAX_AREA or maxX - minX > Geo.MAX_SIDE or maxY - minY > Geo.MAX_SIDE
        or Geo.Perimeter(poly) > Geo.MAX_PERIMETER then
        return "The plot is too large (max 600 yards across, 250000 sq yards, 2400 yards around)."
    end
    return nil
end

function Geo.IsValidName(name)
    return #name <= Geo.MAX_NAME_LENGTH and name:find("[^ ]") ~= nil
        and name:find("[%z\1-\31|]") == nil
end

function Geo.FormatCorners(poly)
    local out = {}
    for i, p in ipairs(poly) do
        out[i] = string.format("%d %d", Geo.Round(p.x), Geo.Round(p.y))
    end
    return table.concat(out, ",")
end

-- Liang-Barsky; returns x1, y1, x2, y2 of the visible part, or nil.
function Geo.ClipSegment(x1, y1, x2, y2, minX, minY, maxX, maxY)
    local dx, dy = x2 - x1, y2 - y1
    local t0, t1 = 0, 1
    local p = { -dx, dx, -dy, dy }
    local q = { x1 - minX, maxX - x1, y1 - minY, maxY - y1 }
    for i = 1, 4 do
        if p[i] == 0 then
            if q[i] < 0 then return nil end
        else
            local t = q[i] / p[i]
            if p[i] < 0 then t0 = math.max(t0, t) else t1 = math.min(t1, t) end
            if t0 > t1 then return nil end
        end
    end
    return x1 + t0 * dx, y1 + t0 * dy, x1 + t1 * dx, y1 + t1 * dy
end

-- Horizontal strips of height h covering the polygon inside the rectangle: {x1, y1, x2, y2} list.
function Geo.FillStrips(poly, h, minX, minY, maxX, maxY)
    local strips, n = {}, #poly
    if n < 3 then return strips end
    local _, lowY, _, highY = Geo.Bounds(poly)
    local y, last = math.max(lowY, minY), math.min(highY, maxY)
    while y < last - EPS do
        local bottom = math.min(y + h, last)
        local mid = (y + bottom) / 2
        local xs = {}
        for i = 1, n do
            local a, b = poly[i], poly[i % n + 1]
            if (a.y > mid) ~= (b.y > mid) then
                xs[#xs + 1] = a.x + (b.x - a.x) * (mid - a.y) / (b.y - a.y)
            end
        end
        table.sort(xs)
        for i = 1, #xs - 1, 2 do
            local x1, x2 = math.max(xs[i], minX), math.min(xs[i + 1], maxX)
            if x2 > x1 then strips[#strips + 1] = { x1, y, x2, bottom } end
        end
        y = bottom
    end
    return strips
end

-- The rest of the file needs the game client.
if not CreateFrame then return end

---------------------------------------------------------------------------------------------------
-- Drawing surface on the world map. Overlay units are those of WorldMapDetailFrame (1002 x 668),
-- y grows downwards. Frames are children of WorldMapButton, so they follow the windowed/full map
-- scale and Magnify-WotLK zooming and scrolling (which clips them) on their own.
---------------------------------------------------------------------------------------------------

local Map = {}
Nova.Map = Map

local DOT_TEXTURE = "Interface\\CHARACTERFRAME\\TempPortraitAlphaMask"
local LINE_TEXTURE = "Interface\\TaxiFrame\\UI-Taxi-Line"

local layers, hovers = {}, {}
local dirty = true
local signature
local tooltipText
local highlightId, highlightUntil
local showPlots = true
local toggle

local root = CreateFrame("Frame", "NovaMapOverlay", WorldMapButton)
root:SetAllPoints(WorldMapButton)
Map.root = root

-- Magnify creates WorldMapScrollFrame as the clipping viewport.
function Map:Viewport()
    return WorldMapScrollFrame or WorldMapDetailFrame
end

function Map:Refresh()
    dirty = true
end

-- Bounds of the map being shown, or nil (cosmic/world map, dungeon floors, unknown maps).
function Map:Bounds()
    local file = GetMapInfo()
    if not file or (GetCurrentMapDungeonLevel and GetCurrentMapDungeonLevel() > 0) then return nil end
    local b = Nova.Maps and Nova.Maps[file]
    if not b or b.left == b.right or b.top == b.bottom then return nil end
    return b, file
end

-- Frame units per UIParent unit: keeps lines and dots the same size on screen at any zoom.
function Map:PixelSize()
    return UIParent:GetEffectiveScale() / root:GetEffectiveScale()
end

function Map:WorldToOverlay(b, x, y)
    local fx, fy = Geo.WorldToFraction(b, x, y)
    return fx * root:GetWidth(), fy * root:GetHeight()
end

function Map:OverlayToWorld(b, px, py)
    return Geo.FractionToWorld(b, px / root:GetWidth(), py / root:GetHeight())
end

-- Cursor in overlay units; nil when it is not over the visible part of the map.
function Map:Cursor()
    if not root:GetLeft() or not self:Viewport():IsMouseOver() then return nil end
    local x, y = GetCursorPosition()
    local scale = root:GetEffectiveScale()
    return x / scale - root:GetLeft(), root:GetTop() - y / scale
end

-- True when the given screen point of a frame's center lies inside the viewport.
function Map:IsInViewport(frame)
    local view = self:Viewport()
    local x, y = frame:GetCenter()
    if not x or not view:GetLeft() then return false end
    local s, v = frame:GetEffectiveScale(), view:GetEffectiveScale()
    x, y = x * s, y * s
    return x >= view:GetLeft() * v and x <= view:GetRight() * v
        and y >= view:GetBottom() * v and y <= view:GetTop() * v
end

-- Restricts clicks of a map sized frame to the viewport: scrolled out parts still take the mouse.
function Map:ClampHitRect(frame)
    local view = self:Viewport()
    if not view:GetLeft() or not frame:GetLeft() then return end
    local v = view:GetEffectiveScale() / frame:GetEffectiveScale()
    local l = math.max(0, view:GetLeft() * v - frame:GetLeft())
    local r = math.max(0, frame:GetRight() - view:GetRight() * v)
    local t = math.max(0, frame:GetTop() - view:GetTop() * v)
    local b = math.max(0, view:GetBottom() * v - frame:GetBottom())
    frame:SetHitRectInsets(l, r, t, b)
end

-- Takes a window out of UISpecialFrames, so that opening the map does not close it.
function Map:KeepOpen(name)
    for i = #UISpecialFrames, 1, -1 do
        if UISpecialFrames[i] == name then table.remove(UISpecialFrames, i) end
    end
end

local Layer = {}
Layer.__index = Layer

local function acquire(pool, create)
    pool.used = pool.used + 1
    local item = pool[pool.used]
    if not item then
        item = create()
        pool[pool.used] = item
    end
    item:Show()
    return item
end

function Layer:Clear()
    for _, pool in pairs(self.pools) do
        for i = 1, pool.used do pool[i]:Hide() end
        pool.used = 0
    end
end

-- Line clipped to the map; width in screen pixels.
function Layer:Line(x1, y1, x2, y2, width, r, g, b, a)
    local W, H = root:GetWidth(), root:GetHeight()
    x1, y1, x2, y2 = Geo.ClipSegment(x1, y1, x2, y2, 0, 0, W, H)
    if not x1 then return end
    local frame = self.frame
    local t = acquire(self.pools.lines, function()
        local tex = frame:CreateTexture(nil, "OVERLAY")
        tex:SetTexture(LINE_TEXTURE)
        return tex
    end)
    t:SetVertexColor(r, g, b, a or 1)
    t:ClearAllPoints()
    -- The visible core of the taxi line texture is about an eighth of the requested width.
    DrawRouteLine(t, frame, x1, -y1, x2, -y2, width * 8 * Map:PixelSize(), "TOPLEFT")
end

function Layer:Rect(x1, y1, x2, y2, r, g, b, a)
    local frame = self.frame
    local t = acquire(self.pools.rects, function() return frame:CreateTexture(nil, "ARTWORK") end)
    t:SetTexture(r, g, b, a)
    t:ClearAllPoints()
    t:SetPoint("TOPLEFT", frame, "TOPLEFT", x1, -y1)
    t:SetWidth(x2 - x1)
    t:SetHeight(y2 - y1)
end

-- Round marker; size in screen pixels. Dots outside the map are skipped.
function Layer:Dot(x, y, size, r, g, b, a)
    if x < 0 or y < 0 or x > root:GetWidth() or y > root:GetHeight() then return end
    local frame = self.frame
    local t = acquire(self.pools.dots, function()
        local tex = frame:CreateTexture(nil, "OVERLAY")
        tex:SetTexture(DOT_TEXTURE)
        return tex
    end)
    t:SetVertexColor(r, g, b, a or 1)
    t:ClearAllPoints()
    t:SetPoint("CENTER", frame, "TOPLEFT", x, -y)
    local s = size * Map:PixelSize()
    t:SetWidth(s)
    t:SetHeight(s)
end

-- Polygon in overlay units: translucent fill and outline.
function Layer:Polygon(points, color, fillAlpha, width)
    local r, g, b = color[1], color[2], color[3]
    local W, H = root:GetWidth(), root:GetHeight()
    if #points >= 3 and fillAlpha > 0 then
        local _, minY, _, maxY = Geo.Bounds(points)
        local height = math.max(2 * Map:PixelSize(), (math.min(maxY, H) - math.max(minY, 0)) / 150)
        for _, s in ipairs(Geo.FillStrips(points, height, 0, 0, W, H)) do
            self:Rect(s[1], s[2], s[3], s[4], r, g, b, fillAlpha)
        end
    end
    local n = #points
    for i = 1, (n > 2 and n or n - 1) do
        local p, q = points[i], points[i % n + 1]
        self:Line(p.x, p.y, q.x, q.y, width, r, g, b, 1)
    end
end

-- draw(layer, bounds, file) is called on every redraw; bounds is nil on unsupported maps.
function Map:AddLayer(level, draw)
    local frame = CreateFrame("Frame", nil, root)
    frame:SetAllPoints(root)
    local layer = setmetatable({ frame = frame, level = level, draw = draw,
        pools = { lines = { used = 0 }, rects = { used = 0 }, dots = { used = 0 } } }, Layer)
    layers[#layers + 1] = layer
    dirty = true
    return layer
end

-- fn(px, py, bounds) returns a list of tooltip lines or nil; higher priority is asked first.
function Map:AddHover(priority, fn)
    hovers[#hovers + 1] = { priority = priority, fn = fn }
    table.sort(hovers, function(a, b) return a.priority > b.priority end)
end

local function redraw()
    local b, file = Map:Bounds()
    local level = WorldMapButton:GetFrameLevel()
    root:SetFrameLevel(level + 1)
    for _, layer in ipairs(layers) do
        layer.frame:SetFrameLevel(level + layer.level)
        layer:Clear()
        layer.draw(layer, b, file)
    end
end

local function updateTooltip()
    local lines
    local focus = GetMouseFocus()
    if focus == WorldMapButton or (focus and focus.novaMap) then
        local px, py = Map:Cursor()
        local b = px and Map:Bounds()
        if b then
            for _, hover in ipairs(hovers) do
                lines = hover.fn(px, py, b)
                if lines then break end
            end
        end
    end
    local text = lines and table.concat(lines, "\n")
    if text == tooltipText and (not text or WorldMapTooltip:IsShown()) then return end
    if lines then
        WorldMapTooltip:SetOwner(WorldMapFrame, "ANCHOR_CURSOR")
        WorldMapTooltip:SetText(lines[1], 1, 0.82, 0)
        for i = 2, #lines do WorldMapTooltip:AddLine(lines[i], 1, 1, 1) end
        WorldMapTooltip:Show()
    elseif tooltipText then
        WorldMapTooltip:Hide()
    end
    tooltipText = text
end

root:SetScript("OnUpdate", function()
    local _, file = Map:Bounds()
    local current = string.format("%s:%.4f:%.0f", file or "", root:GetEffectiveScale(), root:GetWidth() or 0)
    if highlightUntil and GetTime() > highlightUntil then
        highlightId, highlightUntil, dirty = nil, nil, true
    end
    if dirty or current ~= signature then
        signature, dirty = current, false
        redraw()
    end
    updateTooltip()
end)

local events = CreateFrame("Frame")
events:RegisterEvent("WORLD_MAP_UPDATE")
events:SetScript("OnEvent", function() dirty = true end)

---------------------------------------------------------------------------------------------------
-- Plots
---------------------------------------------------------------------------------------------------

local COLORS = {
    sale = { 0.2, 0.9, 0.3 },
    mine = { 0.3, 0.65, 1 },
    owned = { 0.95, 0.4, 0.25 },
    frozen = { 0.65, 0.65, 0.65 },
}

local function truthy(v)
    return v and v ~= 0 and v ~= "0"
end

local function plotStatus(plot)
    if truthy(plot.frozen) then return "frozen", "Frozen" end
    if truthy(plot.mine) then return "mine", "Yours" end
    if truthy(plot.sold) then return "owned", "Owned" end
    return "sale", "For sale"
end

local shown = {} -- polygons of the last redraw, for hit tests

-- Outline of a plot in overlay units.
function Map:Project(b, corners)
    local points = {}
    for i, c in ipairs(corners) do
        local px, py = self:WorldToOverlay(b, c.x, c.y)
        points[i] = { x = px, y = py }
    end
    return points
end

Map:AddLayer(2, function(layer, b)
    shown = {}
    if not b or not showPlots then return end
    local W, H = root:GetWidth(), root:GetHeight()
    local highlighted
    for id, plot in pairs(Nova.plots or {}) do
        if plot.map == b.map and id ~= Map.hiddenPlot and #plot.corners >= 3 then
            local points = Map:Project(b, plot.corners)
            local minX, minY, maxX, maxY = Geo.Bounds(points)
            if maxX >= 0 and minX <= W and maxY >= 0 and minY <= H then
                shown[#shown + 1] = { plot = plot, points = points }
                local color = COLORS[plotStatus(plot)]
                if id == highlightId then
                    highlighted = points
                    layer:Polygon(points, color, 0.45, 2)
                else
                    layer:Polygon(points, color, 0.22, 2)
                end
            end
        end
    end
    if highlighted then
        local n = #highlighted
        for i = 1, n do
            local p, q = highlighted[i], highlighted[i % n + 1]
            layer:Line(p.x, p.y, q.x, q.y, 4, 1, 1, 0.2, 1)
        end
    end
end)

-- The plot drawn under the given overlay point, or nil.
function Map:PlotAt(px, py)
    local p = { x = px, y = py }
    for _, entry in ipairs(shown) do
        if Geo.Contains(entry.points, p) then return entry.plot end
    end
end

Map:AddHover(1, function(px, py)
    local plot = Map:PlotAt(px, py)
    if not plot then return nil end
    local key, status = plotStatus(plot)
    local lines = { plot.name, "Status: " .. status }
    if key == "sale" then lines[#lines + 1] = "Price: " .. Nova:FormatMoney(plot.price) end
    return lines
end)

toggle = CreateFrame("CheckButton", "NovaMapPlotsCheck", WorldMapFrame, "UICheckButtonTemplate")
toggle:SetWidth(24)
toggle:SetHeight(24)
_G[toggle:GetName() .. "Text"]:SetText("Show plots")
toggle:SetChecked(true)
toggle:SetScript("OnClick", function(self)
    showPlots = self:GetChecked() and true or false
    dirty = true
end)
toggle:SetScript("OnShow", function(self)
    self:ClearAllPoints()
    self:SetPoint("TOPLEFT", Map:Viewport(), "TOPLEFT", 4, -4)
    self:SetFrameLevel(WorldMapButton:GetFrameLevel() + 20)
end)

root:SetScript("OnShow", function()
    dirty = true
    toggle:Hide()
    toggle:Show()
end)

root:SetScript("OnHide", function()
    if tooltipText then
        WorldMapTooltip:Hide()
        tooltipText = nil
    end
end)

Nova:OnEvent("PLOTS_CHANGED", function() dirty = true end)

---------------------------------------------------------------------------------------------------
-- Opening the map
---------------------------------------------------------------------------------------------------

local zoneIndex -- mapFileName -> {continent, zone}

-- 3.3.5 has no lookup from a map file name to SetMapZoom arguments, so walk all zones once.
local function buildZoneIndex()
    zoneIndex = {}
    for continent = 1, select("#", GetMapContinents()) do
        for zone = 0, select("#", GetMapZones(continent)) do
            SetMapZoom(continent, zone)
            local file = GetMapInfo()
            if file then zoneIndex[file] = { continent, zone } end
        end
    end
end

-- The zone in which the point is the most central; continents only as a fallback.
local function findZone(mapId, x, y)
    local best, bestScore
    for file, index in pairs(zoneIndex) do
        local b = Nova.Maps[file]
        if b and b.map == mapId and b.left ~= b.right and b.top ~= b.bottom then
            local fx, fy = Geo.WorldToFraction(b, x, y)
            if fx >= 0 and fx <= 1 and fy >= 0 and fy <= 1 then
                local score = math.max(math.abs(fx - 0.5), math.abs(fy - 0.5))
                if index[2] == 0 then score = score + 10 end
                if not bestScore or score < bestScore then
                    best, bestScore = index, score
                end
            end
        end
    end
    return best
end

local function openMap()
    if not WorldMapFrame:IsShown() then ShowUIPanel(WorldMapFrame) end
end
Map.Open = openMap

local function enablePlots()
    showPlots = true
    toggle:SetChecked(true)
    dirty = true
end

function Nova:ShowOnMap(plotId)
    local plot = self.plots and self.plots[tonumber(plotId)]
    if not plot or #plot.corners < 3 then
        self:Print("That plot is not known yet, try again in a moment.")
        self:RefreshPlots()
        return
    end
    openMap()
    enablePlots()
    if not zoneIndex then buildZoneIndex() end
    local minX, minY, maxX, maxY = Geo.Bounds(plot.corners)
    local zone = findZone(plot.map, (minX + maxX) / 2, (minY + maxY) / 2)
    if zone then
        SetMapZoom(zone[1], zone[2])
    else
        SetMapToCurrentZone()
        self:Print("No map found for " .. plot.name .. ".")
    end
    highlightId, highlightUntil = tonumber(plotId), GetTime() + 10
    dirty = true
end
