-- The windows of the Land Registry clerk (also the plot list of the main menu) and of a plot sign,
-- and the scrolling list of custom rows shared with the other windows.

local addonName, Nova = ...

local ROWS = 10
local ROW_HEIGHT = 26

-- A scrolling list of "count" rows. build(row) creates the widgets of a row once, update(row, item)
-- fills them. The frame is positioned by the caller; list:SetItems(items) redraws it.
function Nova:CreateList(parent, name, width, count, rowHeight, build, update)
    local list = CreateFrame("Frame", nil, parent)
    list:SetWidth(width)
    list:SetHeight(count * rowHeight)
    list.items = {}
    list.rows = {}

    -- The scroll bar of the template hangs outside the right edge.
    local scroll = CreateFrame("ScrollFrame", name, list, "FauxScrollFrameTemplate")
    scroll:SetPoint("TOPLEFT", 0, 0)
    scroll:SetPoint("BOTTOMRIGHT", -24, 0)

    for i = 1, count do
        local row = CreateFrame("Button", nil, list)
        row:SetWidth(width - 26)
        row:SetHeight(rowHeight)
        row:SetPoint("TOPLEFT", 0, -(i - 1) * rowHeight)
        row:SetHighlightTexture("Interface\\QuestFrame\\UI-QuestTitleHighlight", "ADD")
        build(row)
        list.rows[i] = row
    end

    function list:Redraw()
        FauxScrollFrame_Update(scroll, #self.items, count, rowHeight)
        local offset = FauxScrollFrame_GetOffset(scroll)
        for i = 1, count do
            local row = self.rows[i]
            local item = self.items[i + offset]
            row.item = item
            if item then
                update(row, item)
                row:Show()
            else
                row:Hide()
            end
        end
    end

    -- The rows lie above the scroll frame, so the wheel is handled here too.
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta)
        local bar = _G[name .. "ScrollBar"]
        bar:SetValue(bar:GetValue() - delta * rowHeight * 3)
    end)

    function list:SetItems(items)
        self.items = items
        self:Redraw()
    end

    function list:ScrollToTop()
        FauxScrollFrame_SetOffset(scroll, 0)
        _G[name .. "ScrollBar"]:SetValue(0)
    end

    -- Scrolls just enough to make the item at "index" visible.
    function list:Reveal(index)
        local offset = FauxScrollFrame_GetOffset(scroll)
        local wanted = offset
        if index <= offset then
            wanted = index - 1
        elseif index > offset + count then
            wanted = index - count
        end

        if wanted ~= offset then
            FauxScrollFrame_SetOffset(scroll, wanted)
            _G[name .. "ScrollBar"]:SetValue(wanted * rowHeight)
            self:Redraw()
        end
    end

    scroll:SetScript("OnVerticalScroll", function(frame, value)
        FauxScrollFrame_OnVerticalScroll(frame, value, rowHeight, function() list:Redraw() end)
    end)

    return list
end

function Nova:CreateText(parent, font, width, justify)
    local text = parent:CreateFontString(nil, "ARTWORK", font or "GameFontHighlightSmall")
    if width then
        text:SetWidth(width)
    end
    text:SetJustifyH(justify or "LEFT")
    return text
end

function Nova:SortedPlots()
    local plots = {}
    for _, plot in pairs(self.plots) do
        plots[#plots + 1] = plot
    end
    table.sort(plots, function(a, b) return tonumber(a.id) < tonumber(b.id) end)
    return plots
end

function Nova:DescribePlot(plot)
    local status
    if plot.mine then
        status = "|cff40ff40Yours|r"
    elseif plot.sold then
        status = "|cffff8040Owned|r"
    else
        status = "|cffffd100For sale|r"
    end

    if plot.frozen then
        status = status .. ", frozen"
    end

    return status
end

---------------------------------------------------------------------------------------------------
-- Registry

local registry
local atClerk = false   -- buying works only in the window the clerk opened
local buying = false

local function RedrawRegistry()
    if registry and registry:IsShown() then
        local plots = Nova:SortedPlots()
        registry.list:SetItems(plots)
        if #plots == 0 then
            registry.empty:Show()
        else
            registry.empty:Hide()
        end
    end
end

local function SetRegistryStatus(text, ok)
    registry.status:SetText(text or "")
    if ok then
        registry.status:SetTextColor(0.25, 1, 0.25)
    else
        registry.status:SetTextColor(1, 0.3, 0.3)
    end
end

local function Buy(plotId)
    if buying then
        return
    end

    buying = GetTime()
    SetRegistryStatus("Buying...", true)
    Nova:Request("BUY", { plotId }, function(ok, message)
        buying = false
        SetRegistryStatus(message, ok)
        if message and message ~= "" then
            Nova:Print(message)
        end
        Nova:RefreshPlots()
    end)
end

StaticPopupDialogs["NOVA_BUY_PLOT"] = {
    text = "Buy %s for %s?",
    button1 = YES,
    button2 = NO,
    OnAccept = function(_, plotId) Buy(plotId) end,
    timeout = 0,
    whileDead = 1,
    hideOnEscape = 1
}

local function CreateRegistry()
    registry = Nova:CreateWindow("NovaRegistryFrame", "Land Registry", 560, 370)

    local list = Nova:CreateList(registry, "NovaRegistryScroll", 530, ROWS, ROW_HEIGHT, function(row)
        row.name = Nova:CreateText(row, "GameFontNormal", 160)
        row.name:SetHeight(ROW_HEIGHT)
        row.name:SetPoint("LEFT", 2, 0)
        row.state = Nova:CreateText(row, nil, 90)
        row.state:SetPoint("LEFT", row.name, "RIGHT", 4, 0)
        row.price = Nova:CreateText(row, nil, 100, "RIGHT")
        row.price:SetPoint("LEFT", row.state, "RIGHT", 2, 0)

        row.buy = Nova:CreateButton(row, "Buy", 50, 20, function()
            local plot = row.item
            StaticPopup_Show("NOVA_BUY_PLOT", plot.name, Nova:FormatMoney(plot.price), plot.id)
        end)
        row.buy:SetPoint("RIGHT", -2, 0)
        row.map = Nova:CreateButton(row, "Show on map", 90, 20, function() Nova:ShowOnMap(row.item.id) end)
        row.map:SetPoint("RIGHT", row.buy, "LEFT", -4, 0)
    end, function(row, plot)
        row.name:SetText(plot.name)
        row.state:SetText(Nova:DescribePlot(plot))
        row.price:SetText(plot.sold and "" or Nova:FormatMoney(plot.price))
        if plot.sold or not atClerk then
            row.buy:Hide()
        else
            row.buy:Show()
        end
    end)
    list:SetPoint("TOPLEFT", 16, -40)
    registry.list = list

    registry.empty = Nova:CreateText(registry, "GameFontDisable", 400, "CENTER")
    registry.empty:SetPoint("CENTER", list, "CENTER", 0, 0)
    registry.empty:SetText("There are no land plots yet.")

    registry.status = Nova:CreateText(registry, "GameFontHighlightSmall", 520)
    registry.status:SetPoint("TOPLEFT", list, "BOTTOMLEFT", 2, -12)

    registry:SetScript("OnShow", RedrawRegistry)
    registry:HookScript("OnHide", function() StaticPopup_Hide("NOVA_BUY_PLOT") end)
end

local function ShowList(fromClerk)
    atClerk = fromClerk
    if not registry then
        CreateRegistry()
    end

    -- A reply lost on the way must not block buying for good.
    if buying and GetTime() - buying > 30 then
        buying = false
    end

    registry:SetTitle(atClerk and "Land Registry" or "Land plots")
    SetRegistryStatus("")
    if not atClerk then
        StaticPopup_Hide("NOVA_BUY_PLOT")
        registry.status:SetTextColor(1, 0.82, 0)
        registry.status:SetText("Plots are bought at the Land Registry clerk.")
    end
    registry:Show()
    RedrawRegistry()
    Nova:RefreshPlots()
end

-- The "Plots" button of the main window: the list without buying.
function Nova:ShowPlots()
    ShowList(false)
end

---------------------------------------------------------------------------------------------------
-- Sign

local sign

local function RedrawSign()
    if not sign or not sign:IsShown() then
        return
    end

    local plot = Nova.plots[sign.plotId]
    if not plot then
        sign.name:SetText("Loading...")
        sign.state:SetText("")
        sign.price:SetText("")
        sign.map:Disable()
        return
    end

    sign.name:SetText(plot.name)
    sign.state:SetText("Status: " .. Nova:DescribePlot(plot))
    sign.price:SetText(plot.sold and "" or "Price: " .. Nova:FormatMoney(plot.price) ..
        "\nBuy it at the Land Registry clerk.")
    sign.map:Enable()
end

local function ShowSign(plotId)
    if not sign then
        sign = Nova:CreateWindow("NovaSignFrame", "Land plot", 280, 170)
        sign:ClearAllPoints()
        sign:SetPoint("TOP", UIParent, "TOP", 0, -120)
        sign.name = Nova:CreateText(sign, "GameFontNormalLarge", 250, "CENTER")
        sign.name:SetPoint("TOP", 0, -38)
        sign.state = Nova:CreateText(sign, "GameFontHighlight", 250, "CENTER")
        sign.state:SetPoint("TOP", sign.name, "BOTTOM", 0, -10)
        sign.price = Nova:CreateText(sign, nil, 250, "CENTER")
        sign.price:SetPoint("TOP", sign.state, "BOTTOM", 0, -8)
        sign.map = Nova:CreateButton(sign, "Show on map", 120, 22, function() Nova:ShowOnMap(sign.plotId) end)
        sign.map:SetPoint("BOTTOM", 0, 16)
    end

    sign.plotId = plotId
    sign:Show()
    RedrawSign()
    if not Nova.plots[plotId] then
        Nova:RefreshPlots()
    end
end

Nova:OnEvent("PLOTS_CHANGED", function()
    RedrawRegistry()
    RedrawSign()
end)

Nova:On("OPEN", function(args)
    if args[1] == "registry" then
        ShowList(true)
    elseif args[1] == "sign" and tonumber(args[2]) then
        ShowSign(tonumber(args[2]))
    end
end)
