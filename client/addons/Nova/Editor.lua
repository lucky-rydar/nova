local addonName, Nova = ...

-- GM plot editor: a panel over the world map, points are edited on the map itself.

local Geo, Map = Nova.Geo, Nova.Map

local CHECK_DELAY = 0.6
local DRAG_THRESHOLD = 3 -- screen pixels before a press becomes a drag
local LIST_ROWS = 14

local window, ui
local draft -- {id, name, map, points, saved = {name, map, points} or nil, undo, redo, rev}
local check -- {rev, ok, message}: the server's answer about the outline
local checkAt -- time of the next PLOT_CHECK
local saving = false
local drag -- {index, x, y, moved}
local note = ""
local buildings = {} -- {id, name, x, y}: would be outside, from the last check or refused save

local catcher, layer
local vertexHandles, midHandles = {}, {}
local update -- refreshes the panel and the map
local updatePanel

local function copyPoints(points)
    local out = {}
    for i, p in ipairs(points) do out[i] = { x = p.x, y = p.y } end
    return out
end

local function samePoints(a, b)
    if #a ~= #b then return false end
    for i = 1, #a do
        if a[i].x ~= b[i].x or a[i].y ~= b[i].y then return false end
    end
    return true
end

local function isDirty()
    if not draft then return false end
    local s = draft.saved
    if not s then return #draft.points > 0 or draft.name ~= "" end
    return draft.name ~= s.name or not samePoints(draft.points, s.points)
end

local function isEditing()
    return window and window:IsShown() and draft ~= nil
end

-- The outline changed: forget the server's verdict and ask again shortly.
local function pointsChanged()
    draft.rev = draft.rev + 1
    check = nil
    checkAt = GetTime() + CHECK_DELAY
    update()
end

local function pushUndo()
    draft.undo[#draft.undo + 1] = copyPoints(draft.points)
    if #draft.undo > 100 then table.remove(draft.undo, 1) end
    draft.redo = {}
end

local function step(from, to)
    if not draft or #from == 0 then return end
    to[#to + 1] = copyPoints(draft.points)
    draft.points = table.remove(from)
    pointsChanged()
end

local function newDraft(plot)
    local d = { id = 0, name = "", points = {}, undo = {}, redo = {}, rev = 0 }
    if plot then
        d.id, d.name, d.map = plot.id, plot.name, plot.map
        d.points = copyPoints(plot.corners)
        d.saved = { name = plot.name, map = plot.map, points = copyPoints(plot.corners) }
    end
    return d
end

local function setDraft(d)
    draft = d
    check, checkAt, drag, note, buildings, saving = nil, nil, nil, "", {}, false
    Map.hiddenPlot = isEditing() and draft.id or nil
    if ui then
        ui.name:SetText(d and d.name or "")
        ui.name:ClearFocus()
    end
    update()
end

local function confirm(text, action)
    ui.confirm.text:SetText(text)
    ui.confirm.action = action
    ui.confirm:Show()
end

local function unlessDirty(action)
    if isDirty() then
        confirm("Discard the unsaved changes?", action)
    else
        action()
    end
end

local function openPlot(id)
    local plot = Nova.plots[id]
    if not plot then return end
    unlessDirty(function() setDraft(newDraft(plot)) end)
end

-- Adds a point (at a world position on the given map); index nil appends.
local function addPoint(mapId, x, y)
    if not draft then return end
    if draft.map and draft.map ~= mapId then
        note = "This plot is on another continent map. Switch back to its zone."
        update()
        return
    end
    if #draft.points >= Geo.MAX_CORNERS then
        note = "A plot can have at most 64 points."
        update()
        return
    end
    pushUndo()
    draft.map = mapId
    draft.points[#draft.points + 1] = { x = Geo.Round(x), y = Geo.Round(y) }
    note = ""
    pointsChanged()
end

---------------------------------------------------------------------------------------------------
-- Server
---------------------------------------------------------------------------------------------------

local function readBuildings(records)
    local out = {}
    for _, r in ipairs(records or {}) do
        out[#out + 1] = { id = tonumber(r[1]), name = r[2], x = tonumber(r[3]), y = tonumber(r[4]) }
    end
    return out
end

local function sendCheck()
    checkAt = nil
    if not draft or Geo.Validate(draft.points) then return end
    local d, rev = draft, draft.rev
    Nova:Request("PLOT_CHECK", { d.id, d.map, Geo.FormatCorners(d.points) }, function(ok, message, _, records)
        if draft ~= d or d.rev ~= rev then return end
        check = { rev = rev, ok = ok, message = message }
        buildings = readBuildings(records)    -- empty unless some would end up outside
        update()
    end)
end

local function save(name, points, mapId)
    local d = draft
    local sent = { name = name, map = mapId, points = copyPoints(points) }
    saving, note = true, "Saving..."
    update()
    Nova:Request("PLOT_SAVE", { d.id, name, mapId, Geo.FormatCorners(points) },
        function(ok, message, extra, records)
            if draft ~= d then
                if not ok then Nova:Print("Plot not saved: " .. message) end
                return
            end
            saving = false
            if ok then
                d.id = tonumber(extra[1]) or d.id
                d.saved = sent
                Map.hiddenPlot = isEditing() and d.id or nil
                buildings = {}
                note = message ~= "" and message or "Saved."
                Nova:RefreshPlots()
            else
                buildings = readBuildings(records)
                note = message
            end
            update()
        end)
end

local function delete(force)
    local d = draft
    Nova:Request("PLOT_DELETE", { d.id, force and 1 or 0 }, function(ok, message, extra)
        if ok then
            Nova:Print(message ~= "" and message or "Plot deleted.")
            if draft == d then setDraft(nil) end
            Nova:RefreshPlots()
        elseif draft == d then
            if extra and extra[1] == "needforce" and not force then
                confirm(message .. "\n\nDelete it anyway?", function() delete(true) end)
            else
                note = message
                update()
            end
        end
    end)
end

---------------------------------------------------------------------------------------------------
-- Map: outline, handles, click catcher
---------------------------------------------------------------------------------------------------

local function moveDragged()
    if not drag or not draft then return end
    if not IsMouseButtonDown("LeftButton") then
        drag = nil
        update()
        return
    end
    local px, py = Map:Cursor()
    local b = px and Map:Bounds()
    if not b or b.map ~= draft.map then return end
    if not drag.moved then
        if math.max(math.abs(px - drag.x), math.abs(py - drag.y)) < DRAG_THRESHOLD * Map:PixelSize() then
            return
        end
        drag.moved = true
        if not drag.inserted then pushUndo() end
    end
    local x, y = Map:OverlayToWorld(b, px, py)
    x, y = Geo.Round(x), Geo.Round(y)
    local p = draft.points[drag.index]
    if p and (p.x ~= x or p.y ~= y) then
        p.x, p.y = x, y
        pointsChanged()
    end
end

local function startDrag(index, inserted)
    local px, py = Map:Cursor()
    if px then drag = { index = index, x = px, y = py, inserted = inserted } end
end

local function createHandle(size, texture, r, g, b)
    local h = CreateFrame("Button", nil, layer.frame)
    h.novaMap = true
    h.size = size
    h.texture = h:CreateTexture(nil, "OVERLAY")
    h.texture:SetAllPoints(h)
    h.texture:SetTexture(texture)
    h.texture:SetVertexColor(r, g, b)
    return h
end

local function vertexHandle(i)
    local h = vertexHandles[i]
    if h then return h end
    h = createHandle(12, "Interface\\CHARACTERFRAME\\TempPortraitAlphaMask", 1, 0.85, 0.1)
    h:SetScript("OnMouseDown", function(_, button)
        if button == "LeftButton" and draft then startDrag(i) end
    end)
    h:SetScript("OnMouseUp", function(_, button)
        if button == "RightButton" and draft and draft.points[i] then
            pushUndo()
            table.remove(draft.points, i)
            drag = nil
            pointsChanged()
        end
    end)
    vertexHandles[i] = h
    return h
end

local function midHandle(i)
    local h = midHandles[i]
    if h then return h end
    h = createHandle(9, "Interface\\CHARACTERFRAME\\TempPortraitAlphaMask", 0.85, 0.85, 0.85)
    h:SetScript("OnMouseDown", function(_, button)
        if button ~= "LeftButton" or not draft then return end
        local p, q = draft.points[i], draft.points[i % #draft.points + 1]
        if not p or #draft.points >= Geo.MAX_CORNERS then return end
        pushUndo()
        table.insert(draft.points, i + 1,
            { x = Geo.Round((p.x + q.x) / 2), y = Geo.Round((p.y + q.y) / 2) })
        startDrag(i + 1, true)
        pointsChanged()
    end)
    midHandles[i] = h
    return h
end

local function placeHandle(h, x, y)
    if x < 0 or y < 0 or x > Map.root:GetWidth() or y > Map.root:GetHeight() then
        h:Hide()
        return
    end
    local size = h.size * Map:PixelSize()
    h:SetWidth(size)
    h:SetHeight(size)
    h:ClearAllPoints()
    h:SetPoint("CENTER", layer.frame, "TOPLEFT", x, -y)
    h:SetFrameLevel(layer.frame:GetFrameLevel() + 2)
    h:Show()
end

local function outlineProblem()
    if not draft then return nil end
    local problem = Geo.Validate(draft.points)
    if problem then return problem end
    if check and check.rev == draft.rev and not check.ok then return check.message end
    return nil
end

local function draw(self, b)
    local vertices = 0
    for _, h in pairs(midHandles) do h.wanted = false end
    if isEditing() and b and draft.map == b.map then
        local points = Map:Project(b, draft.points)
        local color = outlineProblem() and { 1, 0.1, 0.1 } or { 1, 0.85, 0.1 }
        self:Polygon(points, color, 0.2, 2)

        local n = #points
        for i, p in ipairs(points) do
            placeHandle(vertexHandle(i), p.x, p.y)
            vertices = i
        end
        -- With two points the single edge gets a midpoint too; short edges on screen get none.
        for i = 1, (n > 2 and n or n - 1) do
            local p, q = points[i], points[i % n + 1]
            if Geo.Distance(p, q) >= 26 * Map:PixelSize() then
                local h = midHandle(i)
                h.wanted = true
                placeHandle(h, (p.x + q.x) / 2, (p.y + q.y) / 2)
            end
        end
    end
    for i = vertices + 1, #vertexHandles do vertexHandles[i]:Hide() end
    for _, h in pairs(midHandles) do
        if not h.wanted then h:Hide() end
    end

    if window and window:IsShown() and b and draft and draft.map == b.map then
        for _, object in ipairs(buildings) do
            local x, y = Map:WorldToOverlay(b, object.x, object.y)
            local inside = Geo.Contains(draft.points, object)
            self:Dot(x, y, 13, 0, 0, 0)
            self:Dot(x, y, 9, inside and 0.5 or 1, inside and 0.9 or 0.1, inside and 0.5 or 0.1)
        end
    end
end

local function createMapParts()
    layer = Map:AddLayer(8, draw)

    catcher = CreateFrame("Button", nil, layer.frame)
    catcher.novaMap = true
    catcher:SetAllPoints(layer.frame)
    catcher:Hide()

    local pressed
    catcher:SetScript("OnMouseDown", function(_, button)
        local px, py = Map:Cursor()
        pressed = px and { px, py }
        -- Let Magnify pan the zoomed map; its handler reads the global arg1.
        if WorldMapScrollFrame and button == "LeftButton" then
            local handler = WorldMapButton:GetScript("OnMouseDown")
            if handler then handler(WorldMapButton, button) end
        end
    end)
    catcher:SetScript("OnMouseUp", function(_, button)
        local moved = false
        if WorldMapScrollFrame then
            moved = WorldMapScrollFrame.moved
            WorldMapScrollFrame.panning = false
            WorldMapScrollFrame.moved = false
        end
        local px, py = Map:Cursor()
        local start = pressed
        pressed = nil
        if button ~= "LeftButton" or moved or not px or not start then return end
        if not draft then
            local plot = Map:PlotAt(px, py)
            if plot then openPlot(plot.id) end
            return
        end
        local b = Map:Bounds()
        if not b then return end
        local x, y = Map:OverlayToWorld(b, px, py)
        addPoint(b.map, x, y)
    end)

    local driver = CreateFrame("Frame", nil, Map.root)
    driver:SetScript("OnUpdate", function()
        if checkAt and GetTime() >= checkAt and not drag then sendCheck() end
        moveDragged()

        local wanted = false
        if window and window:IsShown() and not ui.confirm:IsShown() then
            if draft then
                wanted = Map:Bounds() ~= nil
            else
                -- Without a draft the map stays navigable; only plots themselves take the click.
                local px, py = Map:Cursor()
                wanted = px ~= nil and Map:PlotAt(px, py) ~= nil
            end
        end
        if wanted then
            catcher:SetFrameLevel(layer.frame:GetFrameLevel() + 1)
            catcher:Show()
            Map:ClampHitRect(catcher)
        else
            catcher:Hide()
        end
        for _, list in ipairs({ vertexHandles, midHandles }) do
            for _, h in pairs(list) do
                if h:IsShown() then h:EnableMouse(Map:IsInViewport(h)) end
            end
        end
    end)

    Map:AddHover(3, function(px, py, b)
        if not window or not window:IsShown() or not draft or draft.map ~= b.map then return nil end
        for _, object in ipairs(buildings) do
            local x, y = Map:WorldToOverlay(b, object.x, object.y)
            if math.abs(px - x) <= 7 * Map:PixelSize() and math.abs(py - y) <= 7 * Map:PixelSize() then
                return { object.name, "Would be outside the plot." }
            end
        end
    end)
end

---------------------------------------------------------------------------------------------------
-- Panel
---------------------------------------------------------------------------------------------------

local function button(parent, text, width, x, y, onClick)
    local b = CreateFrame("Button", nil, parent, "UIPanelButtonTemplate")
    b:SetWidth(width)
    b:SetHeight(22)
    b:SetPoint("TOPLEFT", parent, "TOPLEFT", x, y)
    b:SetText(text)
    b:SetScript("OnClick", onClick)
    return b
end

local function label(parent, y, height, font)
    local text = parent:CreateFontString(nil, "OVERLAY", font or "GameFontHighlightSmall")
    text:SetPoint("TOPLEFT", parent, "TOPLEFT", 16, y)
    text:SetWidth(232)
    text:SetHeight(height)
    text:SetJustifyH("LEFT")
    text:SetJustifyV("TOP")
    return text
end

local function subPanel(parent)
    local f = CreateFrame("Frame", nil, parent)
    f:SetPoint("TOPLEFT", parent, "TOPLEFT", 10, -32)
    f:SetPoint("BOTTOMRIGHT", parent, "BOTTOMRIGHT", -10, 10)
    f:SetBackdrop({ bgFile = "Interface\\Buttons\\WHITE8X8", edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border",
        edgeSize = 14, insets = { left = 3, right = 3, top = 3, bottom = 3 } })
    f:SetBackdropColor(0.05, 0.05, 0.07, 1)
    f:SetFrameLevel(parent:GetFrameLevel() + 10)
    f:EnableMouse(true)
    f:Hide()
    return f
end

local function sortedPlots()
    local list = {}
    for _, plot in pairs(Nova.plots) do list[#list + 1] = plot end
    table.sort(list, function(a, b) return a.name:lower() < b.name:lower() end)
    return list
end

local function createList(parent)
    local list = subPanel(parent)
    list.offset = 0
    list.rows = {}
    local function fill()
        local plots = sortedPlots()
        list.offset = math.max(0, math.min(list.offset, #plots - LIST_ROWS))
        for i, row in ipairs(list.rows) do
            local plot = plots[i + list.offset]
            if plot then
                row.id = plot.id
                row:SetText(plot.name)
                row:Show()
            else
                row:Hide()
            end
        end
        list.title:SetText(#plots == 0 and "There are no plots yet." or "Open a plot (mouse wheel scrolls)")
    end
    list.title = list:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    list.title:SetPoint("TOPLEFT", 10, -10)
    for i = 1, LIST_ROWS do
        local row = CreateFrame("Button", nil, list)
        row:SetWidth(220)
        row:SetHeight(20)
        row:SetPoint("TOPLEFT", 10, -10 - i * 20)
        row:SetNormalFontObject(GameFontHighlightSmall)
        row:SetHighlightTexture("Interface\\QuestFrame\\UI-QuestTitleHighlight", "ADD")
        row:SetScript("OnClick", function(self)
            list:Hide()
            openPlot(self.id)
            if Nova.plots[self.id] then Nova:ShowOnMap(self.id) end
        end)
        list.rows[i] = row
    end
    button(list, "Close", 80, 80, -20 * LIST_ROWS - 40, function() list:Hide() end)
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta)
        list.offset = list.offset - delta * 3
        fill()
    end)
    list.Fill = fill
    list:SetScript("OnShow", fill)
    return list
end

-- Also called while the map redraws, so it must not request a redraw itself.
updatePanel = function()
    if not ui then return end

    local dirty = isDirty()
    if not draft then
        ui.title:SetText("No plot selected")
        ui.info:SetText("Press \"New plot\", or open one from the list or by clicking it on the map.")
        ui.problem:SetText("")
    else
        ui.title:SetText((draft.id > 0 and ("Plot #" .. draft.id) or "New plot") .. (dirty and " (unsaved)" or ""))
        ui.info:SetText(string.format("%d points, %d sq yd, %d yd around\n"
            .. "Click the map: add. Drag a yellow point: move.\nRight click it: remove. Grey dot: insert.",
            #draft.points, Geo.Area(draft.points), Geo.Perimeter(draft.points)))
        local problem = outlineProblem()
        local b = Map:Bounds()
        if problem then
            ui.problem:SetText("|cffff3030" .. problem .. "|r")
        elseif not Geo.IsValidName(draft.name) then
            ui.problem:SetText("|cffff3030Enter a name (at most 60 bytes, no \"|\").|r")
        elseif b and b.map ~= draft.map then
            ui.problem:SetText("|cffffd000The plot is on another map than the one shown.|r")
        elseif check and check.rev == draft.rev then
            ui.problem:SetText("|cff30ff30The server accepts this outline.|r")
        else
            local moved = not draft.saved or not samePoints(draft.points, draft.saved.points)
            ui.problem:SetText(moved and "Checking..." or "")
        end
    end

    local lines = {}
    if note ~= "" then lines[#lines + 1] = note end
    if #buildings > 0 then
        lines[#lines + 1] = "Buildings in the way:"
        for i, object in ipairs(buildings) do
            if i > 8 then
                lines[#lines + 1] = "... and " .. (#buildings - 8) .. " more (see the map)"
                break
            end
            local inside = draft and Geo.Contains(draft.points, object)
            lines[#lines + 1] = "- " .. object.name .. (inside and " (now inside)" or "")
        end
    end
    ui.note:SetText(table.concat(lines, "\n"))

    local function enable(control, on)
        if on then control:Enable() else control:Disable() end
    end
    local valid = draft and not outlineProblem() and Geo.IsValidName(draft.name)
    enable(ui.save, valid and dirty and not saving)
    enable(ui.rename, draft and draft.saved and draft.name ~= draft.saved.name
        and Geo.IsValidName(draft.name) and not saving)
    enable(ui.revert, draft and not saving)
    ui.revert:SetText(dirty and "Revert" or "Close plot")
    enable(ui.delete, draft and draft.id > 0 and not saving)
    enable(ui.undo, draft and #draft.undo > 0)
    enable(ui.redo, draft and #draft.redo > 0)
    enable(ui.where, draft)
end

update = function()
    Map:Refresh()
    updatePanel()
end

local function createPanel()
    window = Nova:CreateWindow("NovaEditor", "Plot editor", 264, 486)
    -- The world map covers UIParent, so the panel lives on the map frame itself.
    window:SetParent(WorldMapFrame)
    window:SetFrameStrata("FULLSCREEN_DIALOG")
    -- Opening the full screen map closes all "special" windows; this one has to stay.
    Map:KeepOpen("NovaEditor")
    window:ClearAllPoints()
    window:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -10, -80)

    ui = {}
    ui.title = label(window, -34, 14, "GameFontNormal")
    ui.new = button(window, "New plot", 112, 16, -54, function()
        unlessDirty(function() setDraft(newDraft()) end)
    end)
    ui.open = button(window, "Open...", 112, 136, -54, function() ui.list:Show() end)

    local name = CreateFrame("EditBox", "NovaEditorName", window, "InputBoxTemplate")
    name:SetPoint("TOPLEFT", window, "TOPLEFT", 22, -82)
    name:SetWidth(150)
    name:SetHeight(20)
    name:SetAutoFocus(false)
    name:SetMaxLetters(Geo.MAX_NAME_LENGTH)
    name:SetScript("OnTextChanged", function(self)
        if draft and self:GetText() ~= draft.name then
            draft.name = self:GetText()
            update()
        end
    end)
    name:SetScript("OnEnterPressed", function(self) self:ClearFocus() end)
    name:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)
    ui.name = name

    ui.rename = button(window, "Rename", 70, 178, -81, function()
        -- Only the name: the outline stays as it is stored.
        save(draft.name, draft.saved.points, draft.saved.map)
    end)

    ui.info = label(window, -110, 40)
    ui.problem = label(window, -154, 36)
    ui.where = button(window, "Add where I stand", 232, 16, -194, function()
        local d = draft
        Nova:Request("WHERE", {}, function(ok, message, extra)
            if draft ~= d then return end
            if ok then
                addPoint(tonumber(extra[1]), tonumber(extra[2]), tonumber(extra[3]))
            else
                note = message
                update()
            end
        end)
    end)
    ui.undo = button(window, "Undo", 112, 16, -220, function() step(draft.undo, draft.redo) end)
    ui.redo = button(window, "Redo", 112, 136, -220, function() step(draft.redo, draft.undo) end)
    ui.save = button(window, "Save", 112, 16, -246, function() save(draft.name, draft.points, draft.map) end)
    ui.revert = button(window, "Revert", 112, 136, -246, function()
        if not isDirty() then
            setDraft(nil)
            return
        end
        confirm("Discard the unsaved changes?", function()
            setDraft(draft.saved and newDraft(Nova.plots[draft.id] or {
                id = draft.id, name = draft.saved.name, map = draft.saved.map, corners = draft.saved.points,
            }) or nil)
        end)
    end)
    ui.delete = button(window, "Delete plot", 232, 16, -272, function()
        confirm("Delete the plot \"" .. draft.saved.name .. "\"?", function() delete(false) end)
    end)
    Nova:AddMobSwitch(window, -298)
    ui.note = label(window, -344, 130)

    ui.list = createList(window)

    -- StaticPopup would open behind the full screen map, hence an own confirmation.
    local ask = subPanel(window)
    ask:SetFrameLevel(window:GetFrameLevel() + 20)
    ask.text = ask:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
    ask.text:SetPoint("TOP", 0, -60)
    ask.text:SetWidth(220)
    button(ask, "Yes", 90, 20, -240, function()
        ask:Hide()
        ask.action()
    end)
    button(ask, "No", 90, 134, -240, function() ask:Hide() end)
    ui.confirm = ask

    window:SetScript("OnShow", function()
        Map.hiddenPlot = draft and draft.id or nil
        update()
    end)
    window:SetScript("OnHide", function(self)
        -- Closed by its button, as opposed to hidden along with the map.
        if not self:IsShown() then
            Map.hiddenPlot = nil
            ui.confirm:Hide()
            ui.list:Hide()
        end
        drag = nil
        Map:Refresh()
    end)

    createMapParts()
    Map:AddLayer(1, function() if window:IsShown() then updatePanel() end end)
end

-- The server's list changed: follow it, but never throw away unsaved edits.
Nova:OnEvent("PLOTS_CHANGED", function()
    if not ui then return end
    if ui.list:IsShown() then ui.list.Fill() end
    if not draft or draft.id == 0 or saving then return end
    local plot = Nova.plots[draft.id]
    local dirty = isDirty()
    if not plot then
        if dirty then
            draft.id, draft.saved = 0, nil
            Map.hiddenPlot = nil
            note = "The plot was deleted on the server; saving would create a new one."
            update()
        else
            setDraft(nil)
        end
        return
    end
    local s = draft.saved
    if s.name == plot.name and samePoints(s.points, plot.corners) then return end
    if dirty then
        draft.saved = { name = plot.name, map = plot.map, points = copyPoints(plot.corners) }
        note = "The plot was changed on the server while you were editing."
        update()
    else
        setDraft(newDraft(plot))
    end
end)

function Nova:ShowEditor()
    if not self.isGM then
        self:Print("The plot editor is for game masters only.")
        return
    end
    if not window then
        createPanel()
        window:Hide()
    end
    Map.Open()
    window:Show()
    Map.hiddenPlot = draft and draft.id or nil
    self:RefreshPlots()
    update()
end
