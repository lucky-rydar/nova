-- The Game Master's window: hands out catalogue items and plot deeds.

local addonName, Nova = ...

local ROWS = 12
local ROW_HEIGHT = 22

local frame
local tab = "items"
local items = {}        -- { id, name }
local loading = false
local granting = false

local function SetStatus(text, ok)
    frame.status:SetText(text or "")
    if ok then
        frame.status:SetTextColor(0.25, 1, 0.25)
    else
        frame.status:SetTextColor(1, 0.3, 0.3)
    end
end

local function Matches(name, search)
    return search == "" or string.find(string.lower(name), search, 1, true) ~= nil
end

local function Redraw()
    if not frame or not frame:IsShown() then
        return
    end

    local search = string.lower(frame.search:GetText() or "")
    local shown = {}
    for _, entry in ipairs(tab == "items" and items or Nova:SortedPlots()) do
        if Matches(entry.name, search) then
            shown[#shown + 1] = entry
        end
    end
    frame.list:SetItems(shown)

    if #shown > 0 then
        frame.empty:Hide()
    else
        frame.empty:SetText(loading and tab == "items" and "Loading..." or "Nothing found.")
        frame.empty:Show()
    end

    if tab == "items" then
        frame.hint:SetText("Give puts one item into your bags.")
    else
        local target = UnitIsPlayer("target") and UnitName("target") or (UnitName("player") .. " (you)")
        frame.hint:SetText("The deed goes to: " .. target .. ". Select a player to change that.")
    end
end

local function SelectTab(name)
    tab = name
    for key, button in pairs(frame.tabs) do
        if key == tab then
            button:LockHighlight()
        else
            button:UnlockHighlight()
        end
    end
    SetStatus("")
    frame.list:ScrollToTop()
    Redraw()
end

local function LoadItems()
    loading = true
    Nova:Request("ITEMS", {}, function(ok, message, _, records)
        loading = false
        if not ok then
            SetStatus(message, false)
        else
            items = {}
            for _, record in ipairs(records) do
                items[#items + 1] = { id = tonumber(record[1]), name = record[2] }
            end
            table.sort(items, function(a, b) return a.name < b.name end)
        end
        Redraw()
    end)
end

local function Report(ok, message)
    SetStatus(message, ok)
    if not ok and message and message ~= "" then
        Nova:Print(message)
    end
end

local function Give(entry)
    if tab == "items" then
        Nova:Request("GIVE", { entry.id }, function(ok, message)
            Report(ok, message ~= "" and message or (ok and "Given: " .. entry.name or "That did not work."))
        end)
    elseif not granting or GetTime() - granting > 10 then
        -- Guards against a double click while the first grant is on its way.
        granting = GetTime()
        Nova:Request("DEED_GRANT", { entry.id }, function(ok, message)
            granting = false
            Report(ok, message ~= "" and message or (ok and "Deed given." or "That did not work."))
            Nova:RefreshPlots()
        end)
    end
end

local function CreateFrames()
    frame = Nova:CreateWindow("NovaAdminFrame", "Game Master: items and deeds", 420, 420)
    frame:ClearAllPoints()
    frame:SetPoint("RIGHT", UIParent, "RIGHT", -60, 0)
    frame.tabs = {}

    frame.tabs.items = Nova:CreateButton(frame, "Items", 90, 22, function() SelectTab("items") end)
    frame.tabs.items:SetPoint("TOPLEFT", 16, -36)
    frame.tabs.deeds = Nova:CreateButton(frame, "Give deed", 90, 22, function() SelectTab("deeds") end)
    frame.tabs.deeds:SetPoint("LEFT", frame.tabs.items, "RIGHT", 4, 0)

    local search = Nova:CreateEditBox(frame, 140, 20)
    search:SetPoint("TOPRIGHT", -18, -37)
    search:SetScript("OnTextChanged", function()
        frame.list:ScrollToTop()
        Redraw()
    end)
    frame.search = search

    local searchLabel = Nova:CreateText(frame, "GameFontNormalSmall")
    searchLabel:SetPoint("RIGHT", search, "LEFT", -10, 0)
    searchLabel:SetText("Search:")

    local list = Nova:CreateList(frame, "NovaAdminScroll", 390, ROWS, ROW_HEIGHT, function(row)
        row.name = Nova:CreateText(row, "GameFontHighlightSmall", 200)
        row.name:SetHeight(ROW_HEIGHT)
        row.name:SetPoint("LEFT", 4, 0)
        row.state = Nova:CreateText(row, "GameFontHighlightSmall", 80)
        row.state:SetPoint("LEFT", row.name, "RIGHT", 4, 0)
        row.give = Nova:CreateButton(row, "Give", 70, 20, function() Give(row.item) end)
        row.give:SetPoint("RIGHT", -2, 0)
        row:SetScript("OnEnter", function()
            if tab == "items" then
                GameTooltip:SetOwner(row, "ANCHOR_RIGHT")
                GameTooltip:SetHyperlink("item:" .. row.item.id)
                GameTooltip:Show()
            end
        end)
        row:SetScript("OnLeave", function() GameTooltip:Hide() end)
    end, function(row, entry)
        row.name:SetText(entry.name)
        row.state:SetText(tab == "deeds" and Nova:DescribePlot(entry) or "")
    end)
    list:SetPoint("TOPLEFT", 16, -66)
    frame.list = list

    frame.empty = Nova:CreateText(frame, "GameFontDisable", 300, "CENTER")
    frame.empty:SetPoint("CENTER", list, "CENTER", -12, 0)

    frame.hint = Nova:CreateText(frame, "GameFontNormalSmall", 390)
    frame.hint:SetPoint("TOPLEFT", list, "BOTTOMLEFT", 2, -10)
    frame.status = Nova:CreateText(frame, "GameFontHighlightSmall", 390)
    frame.status:SetHeight(28)
    frame.status:SetPoint("BOTTOMLEFT", 18, 10)

    frame:RegisterEvent("PLAYER_TARGET_CHANGED")
    frame:HookScript("OnEvent", function(_, event)
        if event == "PLAYER_TARGET_CHANGED" then
            Redraw()
        end
    end)
end

function Nova:ShowItems()
    if not self.isGM then
        self:Print("Only a Game Master can use this window.")
        return
    end

    if not frame then
        CreateFrames()
    end

    frame:Show()
    SelectTab(tab)
    LoadItems()
    self:RefreshPlots()
    Redraw()
end

Nova:OnEvent("PLOTS_CHANGED", Redraw)
