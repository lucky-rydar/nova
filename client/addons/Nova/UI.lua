-- Window factory, shared widgets and the main window.
local addonName, Nova = ...

local widgetCount = 0

-- Several Blizzard templates need the frame to have a name.
local function widgetName()
    widgetCount = widgetCount + 1
    return "NovaWidget" .. widgetCount
end

-- Movable frame with title and close button; hidden until Show(), closed by ESC.
-- window:SetTitle(text) changes the title. Content starts about 36 px below the top, 16 px from the sides.
function Nova:CreateWindow(name, title, width, height)
    local window = CreateFrame("Frame", name, UIParent)
    window:SetWidth(width)
    window:SetHeight(height)
    window:SetPoint("CENTER")
    window:SetFrameStrata("HIGH")
    window:SetToplevel(true)
    window:SetBackdrop({
        bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background",
        edgeFile = "Interface\\DialogFrame\\UI-DialogBox-Border",
        tile = true, tileSize = 32, edgeSize = 32,
        insets = { left = 11, right = 12, top = 12, bottom = 11 },
    })
    window:EnableMouse(true)
    window:SetMovable(true)
    window:SetClampedToScreen(true)
    window:RegisterForDrag("LeftButton")
    window:SetScript("OnDragStart", window.StartMoving)
    window:SetScript("OnDragStop", window.StopMovingOrSizing)

    window.title = window:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    window.title:SetPoint("TOP", 0, -16)
    window.title:SetText(title)
    window.SetTitle = function(self, text) self.title:SetText(text) end

    window.close = CreateFrame("Button", nil, window, "UIPanelCloseButton")
    window.close:SetPoint("TOPRIGHT", -6, -6)

    if name then
        table.insert(UISpecialFrames, name)
    end
    window:Hide()
    return window
end

function Nova:CreateButton(parent, text, width, height, onClick)
    local button = CreateFrame("Button", widgetName(), parent, "UIPanelButtonTemplate")
    button:SetWidth(width)
    button:SetHeight(height or 22)
    button:SetText(text)
    if onClick then
        button:SetScript("OnClick", onClick)
    end
    return button
end

-- font: name of a font object, default "GameFontHighlight"
function Nova:CreateLabel(parent, text, font)
    local label = parent:CreateFontString(nil, "OVERLAY", font or "GameFontHighlight")
    label:SetJustifyH("LEFT")
    label:SetText(text or "")
    return label
end

-- The input border sticks out about 5 px to the left of the box.
function Nova:CreateEditBox(parent, width, height)
    local box = CreateFrame("EditBox", widgetName(), parent, "InputBoxTemplate")
    box:SetWidth(width)
    box:SetHeight(height or 20)
    box:SetAutoFocus(false)
    box:SetScript("OnEscapePressed", box.ClearFocus)
    box:SetScript("OnEnterPressed", box.ClearFocus)
    return box
end

-- Scrolling list of selectable text rows.
--   list:SetItems(items, textOf)  textOf(item) -> string; default tostring. Clears a selection not in items.
--   list:SetSelected(item)        highlight without calling onClick
--   list.selected                 selected item or nil
--   onClick(item) runs when a row is clicked.
function Nova:CreateScrollList(parent, width, height, rowHeight, onClick)
    rowHeight = rowHeight or 18
    local list = CreateFrame("Frame", nil, parent)
    list:SetWidth(width)
    list:SetHeight(height)
    list.items = {}

    local rows = {}
    local visible = math.floor(height / rowHeight)
    local scroll = CreateFrame("ScrollFrame", widgetName(), list, "FauxScrollFrameTemplate")
    scroll:SetPoint("TOPLEFT")
    scroll:SetPoint("BOTTOMRIGHT", -26, 0)  -- room for the scroll bar

    local function update()
        FauxScrollFrame_Update(scroll, #list.items, visible, rowHeight)
        local offset = FauxScrollFrame_GetOffset(scroll)
        for i = 1, visible do
            local row = rows[i]
            local item = list.items[offset + i]
            row.item = item
            if item ~= nil then
                row.text:SetText((list.textOf or tostring)(item))
                if item == list.selected then
                    row:LockHighlight()
                else
                    row:UnlockHighlight()
                end
                row:Show()
            else
                row:Hide()
            end
        end
    end

    for i = 1, visible do
        local row = CreateFrame("Button", nil, list)
        row:SetWidth(width - 26)
        row:SetHeight(rowHeight)
        row:SetPoint("TOPLEFT", 0, -(i - 1) * rowHeight)
        row:SetHighlightTexture("Interface\\QuestFrame\\UI-QuestTitleHighlight", "ADD")
        row.text = row:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        row.text:SetPoint("LEFT", 2, 0)
        row.text:SetPoint("RIGHT", -2, 0)
        row.text:SetHeight(rowHeight)
        row.text:SetJustifyH("LEFT")
        row:SetScript("OnClick", function(self)
            list.selected = self.item
            update()
            if onClick then
                onClick(self.item)
            end
        end)
        rows[i] = row
    end

    scroll:SetScript("OnVerticalScroll", function(self, offset)
        FauxScrollFrame_OnVerticalScroll(self, offset, rowHeight, update)
    end)
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta)
        local bar = _G[scroll:GetName() .. "ScrollBar"]
        bar:SetValue(bar:GetValue() - delta * rowHeight * 3)
    end)

    function list:SetItems(items, textOf)
        self.items = items
        self.textOf = textOf
        local keep
        for _, item in ipairs(items) do
            if item == self.selected then
                keep = item
            end
        end
        self.selected = keep
        update()
    end

    function list:SetSelected(item)
        self.selected = item
        update()
    end

    update()
    return list
end

StaticPopupDialogs["NOVA_CONFIRM"] = {
    text = "%s",
    button1 = YES,
    button2 = NO,
    OnAccept = function(_, onAccept) onAccept() end,
    timeout = 0,
    whileDead = 1,
    hideOnEscape = 1,
}

-- Yes/No popup; onAccept() runs on Yes.
function Nova:Confirm(text, onAccept)
    local popup = StaticPopup_Show("NOVA_CONFIRM", text)
    if popup then
        popup.data = onAccept
    end
end

-- Main window

local mainWindow

local entries = {
    { text = "Plots", method = "ShowPlots" },
    { text = "Plot editor", method = "ShowEditor", gmOnly = true },
    { text = "Items", method = "ShowItems", gmOnly = true },
    { text = "Mobs", method = "ShowMobs" },
}

local function updateMainWindow()
    local y = -40
    for _, entry in ipairs(entries) do
        if entry.gmOnly and not Nova.isGM then
            entry.button:Hide()
        else
            entry.button:ClearAllPoints()
            entry.button:SetPoint("TOP", 0, y)
            entry.button:Show()
            if Nova.ready and Nova[entry.method] then
                entry.button:Enable()
            else
                entry.button:Disable()
            end
            y = y - 28
        end
    end
    mainWindow.status:SetText(Nova.ready and "" or "Waiting for the server...")
    mainWindow:SetHeight(-y + 28)
end

function Nova:ToggleMainWindow()
    if not mainWindow then
        mainWindow = self:CreateWindow("NovaMainWindow", "Nova", 200, 180)
        for _, entry in ipairs(entries) do
            entry.button = self:CreateButton(mainWindow, entry.text, 140, 24, function()
                mainWindow:Hide()
                Nova[entry.method](Nova)
            end)
        end
        mainWindow.status = self:CreateLabel(mainWindow, "", "GameFontDisableSmall")
        mainWindow.status:SetPoint("BOTTOM", 0, 16)
        mainWindow:SetScript("OnShow", updateMainWindow)
    end

    if mainWindow:IsShown() then
        mainWindow:Hide()
    else
        mainWindow:Show()
    end
end

Nova:OnEvent("HELLO", function()
    if mainWindow and mainWindow:IsShown() then
        updateMainWindow()
    end
end)
