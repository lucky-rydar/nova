-- The window of a deed: moves, turns and picks up what is built on the plot.

local addonName, Nova = ...

local ROWS = 9
local ROW_HEIGHT = 20
-- A request without an answer stops blocking the buttons after this many seconds.
local REQUEST_TIMEOUT = 10

local STEPS = { "Small: 0.25 yd, 5 deg", "Medium: 1 yd, 15 deg", "Large: 4 yd, 45 deg" }

local frame
local plotId
local objects = {}      -- in the order shown; { id, name, creature, distance }
local selectedId
local step = 2
local busy              -- time the pending request was sent, or nil
local serial = 0        -- replies to older requests are ignored

local function SetStatus(text, ok)
    frame.status:SetText(text or "")
    if ok then
        frame.status:SetTextColor(0.25, 1, 0.25)
    else
        frame.status:SetTextColor(1, 0.3, 0.3)
    end
end

local function Selected()
    for index, object in ipairs(objects) do
        if object.id == selectedId then
            return object, index
        end
    end
end

local function UpdateButtons()
    local object = Selected()
    for _, button in ipairs(frame.actions) do
        if object and not (object.creature and button.vertical) then
            button:Enable()
        else
            button:Disable()
        end
    end

    frame.selection:SetText(object and object.name or "Select an object in the list.")
end

local function Redraw()
    frame.list:SetItems(objects)
    if #objects == 0 and not busy then
        frame.empty:Show()
    else
        frame.empty:Hide()
    end
    UpdateButtons()
end

local function Begin()
    serial = serial + 1
    busy = GetTime()
    return serial
end

-- Reads the objects of the plot. The order of rows already shown is kept, so that the list does not
-- jump under the cursor after every move, unless "resort" asks for the nearest first.
local function RequestObjects(resort, keepStatus)
    local request = Begin()
    if not keepStatus then
        SetStatus("Loading...", true)
    end

    Nova:Request("OBJECTS", { plotId }, function(ok, message, _, records)
        if request ~= serial then
            return
        end

        busy = nil
        if not ok then
            objects = {}
            selectedId = nil
            SetStatus(message, false)
            Redraw()
            frame.empty:Hide()
            return
        end

        local byId, received = {}, {}
        for _, record in ipairs(records) do
            local distance = tonumber(record[4])
            local object = {
                id = tonumber(record[1]),
                name = record[2],
                creature = record[3] == "1",
                distance = distance and distance >= 0 and distance or nil
            }
            byId[object.id] = object
            received[#received + 1] = object
        end

        local ordered = {}
        if not resort then
            for _, old in ipairs(objects) do
                if byId[old.id] then
                    ordered[#ordered + 1] = byId[old.id]
                    byId[old.id] = nil
                end
            end
        end

        local rest = {}
        for _, object in ipairs(received) do
            if byId[object.id] then
                rest[#rest + 1] = object
            end
        end
        table.sort(rest, function(a, b)
            local da, db = a.distance or 1e9, b.distance or 1e9
            if da ~= db then
                return da < db
            end
            return a.id < b.id
        end)
        for _, object in ipairs(rest) do
            ordered[#ordered + 1] = object
        end

        objects = ordered
        local _, index = Selected()
        if not index then
            selectedId = nil
        end
        if not keepStatus then
            SetStatus("")
        end
        Redraw()
        if index then
            frame.list:Reveal(index)
        end
    end)
end

local function Act(action)
    local object = Selected()
    if not object then
        return
    end

    -- One request at a time: further clicks are dropped until the answer is in.
    if busy and GetTime() - busy < REQUEST_TIMEOUT then
        return
    end

    local request = Begin()
    Nova:Request("ACT", { object.id, action, step }, function(ok, message)
        if request ~= serial then
            return
        end

        busy = nil
        if not ok and (not message or message == "") then
            message = "That did not work."
        end
        SetStatus(message, ok)
        RequestObjects(false, true)
    end)
end

local function CreateFrames()
    frame = Nova:CreateWindow("NovaManageFrame", "Manage buildings", 560, 370)
    -- Off the middle of the screen, where the building being moved is seen.
    frame:ClearAllPoints()
    frame:SetPoint("LEFT", UIParent, "LEFT", 30, 0)

    local list = Nova:CreateList(frame, "NovaManageScroll", 260, ROWS, ROW_HEIGHT, function(row)
        row.selected = row:CreateTexture(nil, "BACKGROUND")
        row.selected:SetAllPoints()
        row.selected:SetTexture(1, 0.82, 0, 0.3)
        row.name = Nova:CreateText(row, "GameFontHighlightSmall", 170)
        row.name:SetHeight(ROW_HEIGHT)
        row.name:SetPoint("LEFT", 4, 0)
        row.distance = Nova:CreateText(row, "GameFontHighlightSmall", 50, "RIGHT")
        row.distance:SetPoint("RIGHT", -4, 0)
        row:SetScript("OnClick", function()
            selectedId = row.item.id
            SetStatus("")
            Redraw()
        end)
    end, function(row, object)
        row.name:SetText(object.name)
        row.distance:SetText(object.distance and string.format("%.0f yd", object.distance) or "")
        if object.id == selectedId then
            row.selected:Show()
        else
            row.selected:Hide()
        end
    end)
    list:SetPoint("TOPLEFT", 14, -40)
    frame.list = list

    frame.empty = Nova:CreateText(frame, "GameFontDisable", 220, "CENTER")
    frame.empty:SetPoint("CENTER", list, "CENTER", -12, 0)
    frame.empty:SetText("Nothing is built on this plot yet.")

    local refresh = Nova:CreateButton(frame, "Refresh", 100, 22, function()
        if not busy or GetTime() - busy >= REQUEST_TIMEOUT then
            RequestObjects(true)
        end
    end)
    refresh:SetPoint("TOPLEFT", list, "BOTTOMLEFT", 0, -8)

    frame.plotName = Nova:CreateText(frame, "GameFontHighlightSmall", 130, "RIGHT")
    frame.plotName:SetPoint("LEFT", refresh, "RIGHT", 8, 0)

    -- Right column.
    local panel = CreateFrame("Frame", nil, frame)
    panel:SetWidth(260)
    panel:SetHeight(270)
    panel:SetPoint("TOPLEFT", 284, -40)

    frame.selection = Nova:CreateText(panel, "GameFontNormal", 260, "CENTER")
    frame.selection:SetHeight(14)
    frame.selection:SetPoint("TOP", 0, 0)

    frame.actions = {}
    local function Button(label, action, width, x, y)
        local button = Nova:CreateButton(panel, label, width, 22, function() Act(action) end)
        button:SetPoint("TOPLEFT", x, -y)
        frame.actions[#frame.actions + 1] = button
        return button
    end

    Button("Move forward", "forward", 110, 75, 22)
    Button("Move left", "left", 100, 27, 48)
    Button("Move right", "right", 100, 133, 48)
    Button("Move back", "back", 110, 75, 74)
    Button("Move up", "up", 110, 17, 104).vertical = true
    Button("Move down", "down", 110, 133, 104).vertical = true
    Button("Turn counterclockwise", "turnleft", 150, 0, 130)
    Button("Turn clockwise", "turnright", 106, 154, 130)

    local stepLabel = Nova:CreateText(panel, "GameFontNormalSmall")
    stepLabel:SetPoint("TOPLEFT", 4, -160)
    stepLabel:SetText("Step:")

    local radios = {}
    for i, label in ipairs(STEPS) do
        local radio = CreateFrame("CheckButton", "NovaManageStep" .. i, panel, "UIRadioButtonTemplate")
        radio:SetPoint("TOPLEFT", 44, -158 - (i - 1) * 18)
        radio:SetChecked(i == step)
        radio:SetHitRectInsets(0, -150, 0, 0)
        radio:SetScript("OnClick", function()
            step = i
            for j, other in ipairs(radios) do
                other:SetChecked(j == step)
            end
        end)
        local text = Nova:CreateText(radio, "GameFontHighlightSmall")
        text:SetPoint("LEFT", radio, "RIGHT", 4, 0)
        text:SetText(label)
        radios[i] = radio
    end

    Button("Bring in front of me", "bring", 150, 0, 220)
    Button("Pick up", "pickup", 106, 154, 220)

    local hint = Nova:CreateText(panel, "GameFontDisableSmall", 260, "CENTER")
    hint:SetPoint("TOPLEFT", 0, -250)
    hint:SetText("Directions are relative to where your character is facing.")

    frame.status = Nova:CreateText(frame, "GameFontHighlightSmall", 530)
    frame.status:SetHeight(28)
    frame.status:SetPoint("BOTTOMLEFT", 16, 8)
end

local function ShowDeed(id)
    if not frame then
        CreateFrames()
    end

    if id ~= plotId then
        plotId = id
        objects = {}
        selectedId = nil
        frame.list:ScrollToTop()
    end

    local plot = Nova.plots[id]
    frame.plotName:SetText(plot and plot.name or "")
    frame:Show()
    busy = nil
    RequestObjects(true)
    Redraw()
end

Nova:On("OPEN", function(args)
    if args[1] == "deed" and tonumber(args[2]) then
        ShowDeed(tonumber(args[2]))
    end
end)
