-- The settings menu, built on the client's own dropdown (UIDropDownMenu) from Nampower.cmdtable.
-- Groups open the next menu level. A range opens a level that holds a slider and a number box
-- in place of buttons, so the stock dropdown opens, places, closes and times it out like any
-- other submenu.

local MENU_NAME = "NampowerSettingsMenu"
local ICON = "Interface\\Icons\\inv_misc_book_04"
local SLIDER_LEVEL_WIDTH = 230

local menu = CreateFrame("Frame", MENU_NAME, UIParent)
menu.displayMode = "MENU"

local function sortedChildren(group)
	local children = {}
	for key, option in pairs(group.args) do
		table.insert(children, { key = key, option = option })
	end
	table.sort(children, function(a, b)
		local orderA, orderB = a.option.order or 100, b.option.order or 100
		if orderA ~= orderB then
			return orderA < orderB
		end
		return a.key < b.key
	end)
	return children
end

-- slider level ------------------------------------------------------------------------------

local panel = CreateFrame("Frame", nil, UIParent)
panel:Hide()
panel:EnableMouse(true)
panel:SetHeight(2 * UIDROPDOWNMENU_BUTTON_HEIGHT)

local slider = CreateFrame("Slider", MENU_NAME .. "Slider", panel, "OptionsSliderTemplate")
local box = CreateFrame("EditBox", MENU_NAME .. "Box", panel, "InputBoxTemplate")
box:SetWidth(40)
box:SetHeight(20)
box:SetAutoFocus(false)
box:SetMaxLetters(5)
box:SetPoint("RIGHT", panel, "RIGHT", 0, 4)
slider:SetPoint("LEFT", panel, "LEFT", 0, 4)
slider:SetPoint("RIGHT", box, "LEFT", -12, 0)
slider:EnableMouseWheel(true)

local rangeOption -- the range the slider level edits
local updating -- set while the slider and box are written from code

local function snap(value)
	local o = rangeOption
	value = o.min + math.floor((value - o.min) / o.step + 0.5) * o.step
	if value < o.min then
		return o.min
	elseif value > o.max then
		return o.max
	end
	return value
end

local function show(value)
	updating = true
	slider:SetValue(value)
	box:SetText(tostring(value))
	updating = nil
end

local function apply(value)
	value = snap(value)
	rangeOption.set(value)
	show(value)
end

slider:SetScript("OnValueChanged", function()
	if not updating then
		apply(this:GetValue())
	end
end)
slider:SetScript("OnMouseWheel", function()
	apply(this:GetValue() + arg1 * rangeOption.step)
end)
box:SetScript("OnEnterPressed", function()
	local value = tonumber(this:GetText())
	if value then
		apply(value)
	else
		show(snap(slider:GetValue()))
	end
	this:ClearFocus()
end)
box:SetScript("OnEscapePressed", function()
	show(snap(slider:GetValue()))
	this:ClearFocus()
end)
box:SetScript("OnHide", function()
	this:ClearFocus()
end)

-- the panel lives on a list the whole UI shares: keep it hidden once that list closes, so it
-- does not come back when another menu reuses the list
panel:SetScript("OnHide", function()
	this:Hide()
end)

-- hovering the panel keeps the menu open, as hovering its buttons does
for _, frame in ipairs({ panel, slider, box }) do
	frame:SetScript("OnEnter", function()
		UIDropDownMenu_StopCounting(panel:GetParent())
	end)
	frame:SetScript("OnLeave", function()
		UIDropDownMenu_StartCounting(panel:GetParent())
	end)
end

local function addSliderLevel(option, level)
	local list = getglobal("DropDownList" .. level)

	-- a title row, then two empty rows the panel covers
	UIDropDownMenu_AddButton({ text = option.name, isTitle = 1, notCheckable = 1 }, level)
	UIDropDownMenu_AddButton({ disabled = 1, notCheckable = 1 }, level)
	UIDropDownMenu_AddButton({ disabled = 1, notCheckable = 1 }, level)
	-- the list takes its width from maxWidth when it shows
	if list.maxWidth < SLIDER_LEVEL_WIDTH then
		list.maxWidth = SLIDER_LEVEL_WIDTH
	end

	panel:SetParent(list)
	panel:SetFrameLevel(list:GetFrameLevel() + 5)
	slider:SetFrameLevel(panel:GetFrameLevel() + 1)
	box:SetFrameLevel(panel:GetFrameLevel() + 1)
	local top = -UIDROPDOWNMENU_BORDER_HEIGHT - UIDROPDOWNMENU_BUTTON_HEIGHT
	panel:ClearAllPoints()
	panel:SetPoint("TOPLEFT", list, "TOPLEFT", 15, top)
	panel:SetPoint("TOPRIGHT", list, "TOPRIGHT", -15, top)

	rangeOption = option
	updating = true
	slider:SetMinMaxValues(option.min, option.max)
	slider:SetValueStep(option.step)
	updating = nil
	getglobal(slider:GetName() .. "Low"):SetText(option.min)
	getglobal(slider:GetName() .. "High"):SetText(option.max)
	show(snap(tonumber(option.get()) or option.min))
	panel:Show()
end

-- menu levels -------------------------------------------------------------------------------

local function addButton(option, level)
	local info = {
		text = option.name,
		tooltipTitle = option.name,
		tooltipText = option.desc,
	}
	if option.type == "toggle" then
		info.checked = option.get() and 1 or nil
		info.keepShownOnClick = 1
		info.func = function()
			option.set(not option.get())
		end
	elseif option.type == "execute" then
		info.notCheckable = 1
		info.func = option.func
	elseif option.type == "group" or option.type == "range" then
		info.notCheckable = 1
		info.hasArrow = 1
		info.value = option
	else -- header
		info.notCheckable = 1
		info.notClickable = 1
		info.tooltipTitle = nil
	end
	UIDropDownMenu_AddButton(info, level)
end

menu.initialize = function(level)
	local option = level == 1 and Nampower.cmdtable or UIDROPDOWNMENU_MENU_VALUE
	if option.type == "range" then
		addSliderLevel(option, level)
		return
	end
	for _, child in ipairs(sortedChildren(option)) do
		addButton(child.option, level)
	end
end

-- The stock buttons show their tooltip only with Beginner Tooltips on. Show the description
-- on this menu's buttons either way.
for level = 1, UIDROPDOWNMENU_MAXLEVELS do
	for i = 1, UIDROPDOWNMENU_MAXBUTTONS do
		local button = getglobal("DropDownList" .. level .. "Button" .. i)
		local onEnter = button:GetScript("OnEnter")
		button:SetScript("OnEnter", function()
			onEnter()
			if UIDROPDOWNMENU_OPEN_MENU == MENU_NAME and this.tooltipTitle and SHOW_NEWBIE_TIPS ~= "1" then
				GameTooltip:SetOwner(this, "ANCHOR_RIGHT")
				GameTooltip:SetText(this.tooltipTitle, 1, 1, 1)
				if this.tooltipText then
					GameTooltip:AddLine(this.tooltipText, NORMAL_FONT_COLOR.r, NORMAL_FONT_COLOR.g, NORMAL_FONT_COLOR.b, 1)
				end
				GameTooltip:Show()
			end
		end)
	end
end

-- minimap button ----------------------------------------------------------------------------

local MINIMAP_RADIUS = 80

local minimapButton = CreateFrame("Button", MENU_NAME .. "MinimapButton", Minimap)
minimapButton:SetWidth(31)
minimapButton:SetHeight(31)
minimapButton:SetFrameStrata("MEDIUM")
minimapButton:SetFrameLevel(8)
minimapButton:SetHighlightTexture("Interface\\Minimap\\UI-Minimap-ZoomButton-Highlight")
minimapButton:RegisterForDrag("LeftButton")

local icon = minimapButton:CreateTexture(nil, "BACKGROUND")
icon:SetTexture(ICON)
icon:SetWidth(20)
icon:SetHeight(20)
icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
icon:SetPoint("TOPLEFT", minimapButton, "TOPLEFT", 7, -5)

local border = minimapButton:CreateTexture(nil, "OVERLAY")
border:SetTexture("Interface\\Minimap\\MiniMap-TrackingBorder")
border:SetWidth(53)
border:SetHeight(53)
border:SetPoint("TOPLEFT", minimapButton, "TOPLEFT", 0, 0)

local function placeMinimapButton(angle)
	local radians = math.rad(angle)
	minimapButton:ClearAllPoints()
	minimapButton:SetPoint("CENTER", Minimap, "CENTER", MINIMAP_RADIUS * math.cos(radians), MINIMAP_RADIUS * math.sin(radians))
end

local function followCursor()
	local centerX, centerY = Minimap:GetCenter()
	local cursorX, cursorY = GetCursorPosition()
	local scale = Minimap:GetEffectiveScale()
	local angle = math.deg(math.atan2(cursorY / scale - centerY, cursorX / scale - centerX))
	Nampower.db.minimap_angle = angle
	placeMinimapButton(angle)
end

minimapButton:SetScript("OnClick", function()
	GameTooltip:Hide()
	ToggleDropDownMenu(1, nil, menu, this:GetName(), 0, 0)
end)
minimapButton:SetScript("OnDragStart", function()
	this:SetScript("OnUpdate", followCursor)
end)
minimapButton:SetScript("OnDragStop", function()
	this:SetScript("OnUpdate", nil)
end)
minimapButton:SetScript("OnEnter", function()
	GameTooltip:SetOwner(this, "ANCHOR_LEFT")
	GameTooltip:SetText("Nampower")
	GameTooltip:Show()
end)
minimapButton:SetScript("OnLeave", function()
	GameTooltip:Hide()
end)

-- the saved angle is read once the saved variables are in
minimapButton:RegisterEvent("VARIABLES_LOADED")
minimapButton:SetScript("OnEvent", function()
	placeMinimapButton(Nampower.db.minimap_angle)
end)
