local addonName, Nova = ...

-- GM tool: creature spawns of the shown map, listed in a window and drawn as dots.

local Map = Nova.Map

local ROWS = 18
local ROW_HEIGHT = 18
local MAX_DOTS = 2000

local COLORS = {
    { 1, 0.2, 0.2 }, { 0.2, 0.9, 1 }, { 1, 0.9, 0.1 }, { 0.9, 0.3, 1 },
    { 0.3, 1, 0.3 }, { 1, 0.55, 0.1 }, { 1, 1, 1 }, { 0.45, 0.5, 1 },
}

local window, ui
local listFile -- map file the list belongs to
local mobs = {} -- {entry, name, minLevel, maxLevel, count}
local status = ""
local selected = {} -- entry -> {color, name}; kept when the map changes
local nextColor = 0
local spawns = {} -- "file:entry" -> {{x, y}, ...}, false while loading
local dots = {} -- {px, py, entry} of the last redraw
local refreshList

local function request(op, b, extraArg, callback)
    Nova:Request(op, { b.map, b.left, b.right, b.top, b.bottom, extraArg }, callback)
end

local function loadList(b, file)
    listFile, mobs, status = file, {}, b and "Loading..." or "No creature data for this map."
    refreshList()
    if not b then return end
    request("MOB_LIST", b, nil, function(ok, message, _, records)
        if listFile ~= file then return end
        if not ok then
            status = message
        else
            for _, r in ipairs(records) do
                mobs[#mobs + 1] = { entry = tonumber(r[1]), name = r[2], minLevel = tonumber(r[3]),
                    maxLevel = tonumber(r[4]), count = tonumber(r[5]) }
            end
            table.sort(mobs, function(x, y)
                if x.name ~= y.name then return x.name < y.name end
                return x.entry < y.entry
            end)
            status = #mobs == 0 and "No creatures spawn here." or ""
        end
        refreshList()
    end)
end

local function loadSpawns(b, file, entry)
    local key = file .. ":" .. entry
    spawns[key] = false
    request("MOB_SPAWNS", b, entry, function(ok, message, _, records)
        if not ok then
            spawns[key] = nil
            selected[entry] = nil
            status = message
            refreshList()
        else
            local list = {}
            for i, r in ipairs(records) do list[i] = { x = tonumber(r[1]), y = tonumber(r[2]) } end
            spawns[key] = list
        end
        Map:Refresh()
    end)
end

local function draw(layer, b, file)
    dots = {}
    if not window or not window:IsShown() then return end
    if file ~= listFile then
        ui.scroll:SetVerticalScroll(0)
        loadList(b, file)
    end
    if not b then return end
    for entry, info in pairs(selected) do
        local list = spawns[file .. ":" .. entry]
        if list == nil then
            loadSpawns(b, file, entry)
        elseif list then
            local c = info.color
            for _, spawn in ipairs(list) do
                if #dots >= MAX_DOTS then return end
                local x, y = Map:WorldToOverlay(b, spawn.x, spawn.y)
                layer:Dot(x, y, 8, 0, 0, 0, 0.8)
                layer:Dot(x, y, 6, c[1], c[2], c[3])
                dots[#dots + 1] = { x, y, entry }
            end
        end
    end
end

local function filtered()
    local search = ui.search:GetText():lower()
    if search == "" then return mobs end
    local out = {}
    for _, mob in ipairs(mobs) do
        if mob.name:lower():find(search, 1, true) then out[#out + 1] = mob end
    end
    return out
end

local function levels(mob)
    if mob.minLevel == mob.maxLevel then return tostring(mob.minLevel) end
    return mob.minLevel .. "-" .. mob.maxLevel
end

refreshList = function()
    if not ui then return end
    local list = filtered()
    FauxScrollFrame_Update(ui.scroll, #list, ROWS, ROW_HEIGHT)
    local offset = FauxScrollFrame_GetOffset(ui.scroll)
    for i, row in ipairs(ui.rows) do
        local mob = list[i + offset]
        if mob then
            row.mob = mob
            local info = selected[mob.entry]
            row:SetChecked(info and true or false)
            row.text:SetText(string.format("%s |cffaaaaaa[%s] x%d|r", mob.name, levels(mob), mob.count))
            if info then
                row.text:SetTextColor(info.color[1], info.color[2], info.color[3])
            else
                row.text:SetTextColor(1, 1, 1)
            end
            row:Show()
        else
            row:Hide()
        end
    end
    ui.status:SetText(status)
end

local function createWindow()
    window = Nova:CreateWindow("NovaMobs", "Creature spawns", 300, 66 + ROWS * ROW_HEIGHT + 56)
    window:SetParent(WorldMapFrame)
    window:SetFrameStrata("FULLSCREEN_DIALOG")
    Map:KeepOpen("NovaMobs")
    window:ClearAllPoints()
    window:SetPoint("TOPLEFT", UIParent, "TOPLEFT", 10, -80)

    ui = { rows = {} }

    local search = CreateFrame("EditBox", "NovaMobsSearch", window, "InputBoxTemplate")
    search:SetPoint("TOPLEFT", window, "TOPLEFT", 22, -34)
    search:SetWidth(180)
    search:SetHeight(20)
    search:SetAutoFocus(false)
    search:SetScript("OnTextChanged", function()
        FauxScrollFrame_SetOffset(ui.scroll, 0)
        ui.scroll:SetVerticalScroll(0)
        refreshList()
    end)
    search:SetScript("OnEnterPressed", function(self) self:ClearFocus() end)
    search:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)
    ui.search = search

    local clear = CreateFrame("Button", nil, window, "UIPanelButtonTemplate")
    clear:SetPoint("TOPLEFT", window, "TOPLEFT", 210, -33)
    clear:SetWidth(76)
    clear:SetHeight(22)
    clear:SetText("Untick all")
    clear:SetScript("OnClick", function()
        selected, nextColor = {}, 0
        refreshList()
        Map:Refresh()
    end)

    local scroll = CreateFrame("ScrollFrame", "NovaMobsScroll", window, "FauxScrollFrameTemplate")
    scroll:SetPoint("TOPLEFT", window, "TOPLEFT", 12, -62)
    scroll:SetWidth(254)
    scroll:SetHeight(ROWS * ROW_HEIGHT)
    scroll:SetScript("OnVerticalScroll", function(self, offset)
        FauxScrollFrame_OnVerticalScroll(self, offset, ROW_HEIGHT, refreshList)
    end)
    ui.scroll = scroll

    for i = 1, ROWS do
        local row = CreateFrame("CheckButton", nil, window, "UICheckButtonTemplate")
        row:SetWidth(ROW_HEIGHT)
        row:SetHeight(ROW_HEIGHT)
        row:SetPoint("TOPLEFT", window, "TOPLEFT", 14, -62 - (i - 1) * ROW_HEIGHT)
        row:SetHitRectInsets(0, -230, 0, 0)
        row.text = row:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        row.text:SetPoint("LEFT", row, "RIGHT", 2, 0)
        row.text:SetWidth(228)
        row.text:SetHeight(ROW_HEIGHT)
        row.text:SetJustifyH("LEFT")
        row:SetScript("OnClick", function(self)
            local mob = self.mob
            if self:GetChecked() then
                selected[mob.entry] = { color = COLORS[nextColor % #COLORS + 1], name = mob.name,
                    levels = levels(mob) }
                nextColor = nextColor + 1
            else
                selected[mob.entry] = nil
            end
            status = ""
            refreshList()
            Map:Refresh()
        end)
        ui.rows[i] = row
    end

    ui.status = window:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    ui.status:SetPoint("BOTTOMLEFT", window, "BOTTOMLEFT", 16, 14)
    ui.status:SetWidth(270)
    ui.status:SetJustifyH("LEFT")

    window:SetScript("OnShow", function()
        listFile = nil -- reload: spawns may have changed
        spawns = {}
        Map:Refresh()
    end)
    window:SetScript("OnHide", function() Map:Refresh() end)

    Map:AddLayer(5, draw)
    Map:AddHover(2, function(px, py)
        local radius = 5 * Map:PixelSize()
        for _, dot in ipairs(dots) do
            local info = selected[dot[3]]
            if info and math.abs(px - dot[1]) <= radius and math.abs(py - dot[2]) <= radius then
                return { info.name, "Level " .. info.levels, "Entry " .. dot[3] }
            end
        end
    end)
end

function Nova:ShowMobs()
    if not self.isGM then
        self:Print("The creature list is for game masters only.")
        return
    end
    if not window then
        createWindow()
        window:Hide()
    end
    Map.Open()
    window:Show()
    Map:Refresh()
end
