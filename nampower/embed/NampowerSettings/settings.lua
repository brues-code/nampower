local L = Nampower.L

local DEFAULTS = {
	per_character_settings = false,
	show_queued_spell = false,
	queued_spell_posx = 0,
	queued_spell_posy = 0,
	queued_spell_size = 16,
	queued_spell_enable_mouse = true,
	minimap_angle = 180,
}

local events = CreateFrame("Frame")

-- setup queued spell frame
local queuedSpell = CreateFrame("Frame", nil, UIParent)
queuedSpell:SetFrameStrata("HIGH")
queuedSpell.texture = queuedSpell:CreateTexture(nil, "OVERLAY")
queuedSpell.texture:SetAllPoints()
queuedSpell.texture:SetTexCoord(.08, .92, .08, .92)
queuedSpell.texture:SetTexture("Interface\\Icons\\Spell_Nature_HealingWaveLesser") -- set test texture

-- setup dragging
queuedSpell:RegisterForDrag("LeftButton")
queuedSpell:SetMovable(true)

queuedSpell:SetScript("OnDragStart", function()
	this:StartMoving()
end)

local function saveQueuedSpellPosition()
	Nampower.db.queued_spell_posx = queuedSpell:GetLeft()
	Nampower.db.queued_spell_posy = queuedSpell:GetTop()
end

queuedSpell:SetScript("OnDragStop", function()
	this:StopMovingOrSizing()
	saveQueuedSpellPosition()
end)

local NORMAL_QUEUED = 2
local NORMAL_QUEUE_POPPED = 3
local NON_GCD_QUEUED = 4
local NON_GCD_QUEUE_POPPED = 5

local function onSpellQueueEvent(eventCode, spellId)
	if eventCode == NORMAL_QUEUED or eventCode == NON_GCD_QUEUED then
		local texture = GetSpellIconTexture(GetSpellRecField(spellId, "spellIconID"))
		if texture then
			queuedSpell.texture:SetTexture(texture)
			queuedSpell:Show()
		end
	elseif eventCode == NORMAL_QUEUE_POPPED or eventCode == NON_GCD_QUEUE_POPPED then
		queuedSpell:Hide()
	end
end

local function toggleEventListener()
	if Nampower.db.show_queued_spell then
		events:RegisterEvent("SPELL_QUEUE_EVENT")
	else
		events:UnregisterEvent("SPELL_QUEUE_EVENT")
	end
end

-- options -----------------------------------------------------------------------------------
-- A group's args are its options in the order the menu shows them. A CVar option saves each
-- value it sets to Nampower.db under the CVar's name, for the per character settings to
-- restore, unless accountWide keeps it out of them.

local function remember(option, value)
	if not option.accountWide then
		Nampower.db[option.cvar] = value
	end
end

local function cvarToggle(cvar, name, desc)
	local option = { type = "toggle", cvar = cvar, name = name, desc = desc }
	option.get = function()
		return GetCVar(cvar) == "1"
	end
	option.set = function(v)
		remember(option, v)
		SetCVar(cvar, v and "1" or "0")
	end
	return option
end

local function cvarRange(cvar, min, max, step, name, desc)
	local option = { type = "range", cvar = cvar, min = min, max = max, step = step, name = name, desc = desc }
	option.get = function()
		return tonumber(GetCVar(cvar))
	end
	option.set = function(v)
		remember(option, v)
		SetCVar(cvar, v)
	end
	return option
end

-- the CVar in Config.wtf applies on every character
local function accountWide(option)
	option.accountWide = true
	return option
end

local function group(name, desc, args)
	return { type = "group", name = name, desc = desc, args = args }
end

local SPACER = { type = "header", name = " " }

-- calls func(option) for each option the per character settings carry
local function eachCharacterSetting(options, func)
	for _, option in ipairs(options.args) do
		if option.type == "group" then
			eachCharacterSetting(option, func)
		elseif option.cvar and not option.accountWide then
			func(option)
		end
	end
end

-- used when turning on per character settings
local function savePerCharacterSettings()
	eachCharacterSetting(Nampower.options, function(option)
		option.set(option.get()) -- set saves the current value
	end)
end

local function applySavedSettings()
	eachCharacterSetting(Nampower.options, function(option)
		local value = Nampower.db[option.cvar]
		if value ~= nil then
			option.set(value)
		end
	end)
end

Nampower.options = group(nil, nil, {
	{
		type = "toggle",
		name = L["Enable Per Character Settings"],
		desc = L["Whether to use per character settings for all of the NP_ settings.  This will cause settings saved in your character's NampowerSettings.lua to override any global settings in Config.wtf."],
		get = function()
			return Nampower.db.per_character_settings
		end,
		set = function(v)
			if v ~= Nampower.db.per_character_settings then
				Nampower.db.per_character_settings = v
				if v then
					savePerCharacterSettings()
				end
			end
		end,
	},
	cvarToggle("NP_QueueCastTimeSpells", L["Queue Cast Time Spells"], L["Whether to enable spell queuing for spells with a cast time"]),
	cvarToggle("NP_QueueInstantSpells", L["Queue Instant Spells"], L["Whether to enable spell queuing for instant cast spells tied to gcd"]),
	cvarToggle("NP_QueueOnSwingSpells", L["Queue On Swing Spells"], L["Whether to enable on swing spell queuing"]),
	cvarToggle("NP_QueueChannelingSpells", L["Queue Channeling Spells"], L["Whether to enable channeling spell queuing"]),
	cvarToggle("NP_QueueTargetingSpells", L["Queue Targeting Spells"], L["Whether to enable terrain targeting spell queuing"]),
	cvarToggle("NP_QueueSpellsOnCooldown", L["Queue Spells Coming Off Cooldown"], L["Whether to enable spell queuing for spells coming off cooldown"]),
	SPACER,
	group(L["Queue Windows"], L["How much time in ms you have before a cast ends to queue different types of spells"], {
		cvarRange("NP_SpellQueueWindowMs", 0, 5000, 50, L["Spell Queue Window (ms)"], L["The window in ms before a cast finishes where the next will get queued"]),
		cvarRange("NP_OnSwingBufferCooldownMs", 0, 5000, 50, L["On Swing Buffer Cooldown (ms)"], L["The cooldown time in ms after an on swing spell before you can queue on swing spells"]),
		cvarRange("NP_ChannelQueueWindowMs", 0, 5000, 50, L["Channel Queue Window (ms)"], L["The window in ms before a channel finishes where the next will get queued"]),
		cvarRange("NP_TargetingQueueWindowMs", 0, 5000, 50, L["Targeting Queue Window (ms)"], L["The window in ms before a terrain targeting spell finishes where the next will get queued"]),
		cvarRange("NP_CooldownQueueWindowMs", 0, 5000, 50, L["Cooldown Queue Window (ms)"], L["The window in ms before a spell coming off cooldown finishes where the next will get queued"]),
	}),
	SPACER,
	group(L["Cast Options"], L["Options for controlling casting behavior"], {
		cvarToggle("NP_QuickcastTargetingSpells", L["Quickcast Targeting Spells"], L["Whether to enable quick casting for ALL spells with terrain targeting"]),
		cvarToggle("NP_QuickcastOnDoubleCast", L["Quickcast Targeting Spells on Double Cast"], L["Allows casting targeting spells by attempting to cast them twice as opposed to the default client behavior which cancels the targeting indicator"]),
		cvarToggle("NP_DoubleCastToEndChannelEarly", L["Double Cast to End Channel Early"], L["Whether to allow double casting a spell within 350ms to end channeling on the next tick.  Takes into account your ChannelLatencyReductionPercentage."]),
	}),
	SPACER,
	group(L["QOL Options"], L["Quality of life options to prevent common issues"], {
		cvarToggle("NP_PreventRightClickTargetChange", L["Prevent Right Click Target Change"], L["Whether to prevent right-clicking from changing your current target when in combat.  If you don't have a target right click will still change your target even with this on.  This is mainly to prevent accidentally changing targets in combat when trying to adjust your camera."]),
		cvarToggle("NP_SpamProtectionEnabled", L["Spam Protection"], L["Whether to enable spam protection functionality that blocks spamming spells while waiting for the server to respond to your initial cast due to issues spamming can cause"]),
		cvarToggle("NP_PreventRightClickPvPAttack", L["Prevent Right Click PvP Attack"], L["Whether to prevent right-clicking on PvP flagged players to avoid accidental PvP attacks"]),
		cvarToggle("NP_PreventMountingWhenBuffCapped", L["Prevent Mounting When Buff Capped"], L["Whether to prevent mounting when you have 32 buffs (buff capped) and are not already mounted. This prevents the issue where you mount but cannot dismount because the mount aura fails to apply due to the buff cap. When blocked, displays an error message."]),
		cvarToggle("NP_PreserveGreaterDemonAutocast", L["Preserve Greater Demon Autocast"], L["Whether to remember and restore Felguard/Doomguard autocast preferences when swapping or resummoning those greater demons."]),
		cvarToggle("NP_EnableEnhancedTooltips", L["Enable Enhanced Tooltips"], L["Whether to enable nampower's tooltip additions such as spell proc chance, ICD, and item cooldown text."]),
	}),
	SPACER,
	group(L["Advanced options"], L["Collection of various advanced options"], {
		cvarToggle("NP_InterruptChannelsOutsideQueueWindow", L["Interrupt Channels Outside Queue Window"], L["Whether to allow interrupting channels (the original client behavior) when trying to cast a spell outside the channeling queue window"]),
		cvarRange("NP_MinBufferTimeMs", 0, 300, 1, L["Minimum Buffer Time (ms)"], L["The minimum buffer delay in ms added to each cast"]),
		cvarRange("NP_NonGcdBufferTimeMs", 0, 300, 1, L["Non GCD Buffer Time (ms)"], L["The buffer delay in ms added AFTER each cast that is not tied to the gcd"]),
		cvarRange("NP_MaxBufferIncreaseMs", 0, 100, 5, L["Max Buffer Increase (ms)"], L["The maximum amount of time in ms to increase the buffer by when the server rejects a cast"]),
		cvarToggle("NP_RetryServerRejectedSpells", L["Retry Server Rejected Spells"], L["Whether to retry spells that are rejected by the server for these reasons: SPELL_FAILED_ITEM_NOT_READY, SPELL_FAILED_NOT_READY, SPELL_FAILED_SPELL_IN_PROGRESS"]),
		cvarToggle("NP_ReplaceMatchingNonGcdCategory", L["Replace Matching Non GCD Category"], L["Whether to replace any queued non gcd spell when a new non gcd spell with the same non zero StartRecoveryCategory is cast.  Most trinkets and spells are category 0 which are ignored by this setting.  The primary use case is to switch which potion you have queued."]),
		cvarToggle("NP_OptimizeBufferUsingPacketTimings", L["Optimize Buffer Using Packet Timings"], L["Whether to attempt to optimize your buffer using your latency and server packet timings"]),
		cvarRange("NP_ChannelLatencyReductionPercentage", 0, 100, 1, L["Channel Latency Reduction (%)"], L["The percentage of your latency to subtract from the end of a channel duration to optimize cast time while hopefully not losing any ticks"]),
		group(L["Unit Event Filters"], L["Controls which unit identifiers trigger unit events (UNIT_HEALTH, UNIT_COMBAT, etc.). In the base game the same event can fire multiple times for the same unit, once per identifying string (e.g. 'party1', 'raid1', 'mouseover'). Disabling unused identifiers reduces redundant event calls. Note: 'player', 'target', and 'pet' (your own pet) always trigger regardless of these settings, as they are critical."], {
			accountWide(cvarToggle("NP_EnableUnitEventsPet", L["Enable Pet Unit Events"], L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party and raid pet identifiers ('party1pet', 'raid1pet', etc.). Party pets additionally require Enable Party Unit Events to be on; raid pets additionally require Enable Raid Unit Events to be on. Your own pet ('pet') always fires events regardless of this setting."])),
			accountWide(cvarToggle("NP_EnableUnitEventsParty", L["Enable Party Unit Events"], L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for party member identifiers ('party1', 'party2', 'party3', 'party4'). Also required alongside Enable Pet Unit Events for party pet identifiers to fire."])),
			accountWide(cvarToggle("NP_EnableUnitEventsRaid", L["Enable Raid Unit Events"], L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for raid member identifiers ('raid1' through 'raid40'). Also required alongside Enable Pet Unit Events for raid pet identifiers to fire."])),
			accountWide(cvarToggle("NP_EnableUnitEventsMouseover", L["Enable Mouseover Unit Events"], L["Whether to fire unit events (UNIT_HEALTH, UNIT_COMBAT, etc.) for the 'mouseover' unit identifier."])),
			accountWide(cvarToggle("NP_EnableUnitEventsGuid", L["Enable GUID Unit Events"], L["Whether to fire unit events (UNIT_HEALTH, UNIT_MANA, UNIT_AURA, etc.) using the raw GUID as the unit token, mirroring SuperWoW behavior. Fires for every unit the client tracks — not just named tokens like 'player', 'party1', 'raid1' — which can cause significant event spam in raids, BGs, and crowded zones. Older addons (e.g. pfUI) written for standard named tokens may have performance issues receiving GUID-based events. Addons needing GUID tracking (e.g. Automarker, Cursive) should use the new dedicated UNIT_HEALTH_GUID, UNIT_MANA_GUID, etc. events instead, allowing this to be safely disabled."])),
			cvarToggle("NP_EnableUnitEventsGuidFiltering", L["Enable GUID Unit Event Filtering"], L["When enabled, suppresses high-frequency GUID events that cause spam in older addons — specifically UNIT_AURA, UNIT_HEALTH, UNIT_MANA, and similar events below UNIT_COMBAT, plus UNIT_NAME_UPDATE, UNIT_PORTRAIT_UPDATE, UNIT_INVENTORY_CHANGED, and PLAYER_GUILD_UPDATE. UNIT_COMBAT_GUID and other less frequent GUID events are still fired. Has no effect if Enable GUID Unit Events is disabled. This is a direct replacement for the 'Filter GUID Events' option in PerfBoost."]),
		}),
	}),
	SPACER,
	group(L["Queued Spell Display Options"], L["Options for displaying an icon for the queued spell"], {
		{
			type = "toggle",
			name = L["Display queued spell icon"],
			desc = L["Whether to display an icon of the queued spell"],
			get = function()
				return Nampower.db.show_queued_spell
			end,
			set = function(v)
				Nampower.db.show_queued_spell = v
				toggleEventListener()
			end,
		},
		{
			type = "range",
			name = L["Icon size"],
			desc = L["Change the spell icon size"],
			min = 8,
			max = 48,
			step = 1,
			get = function()
				return Nampower.db.queued_spell_size
			end,
			set = function(v)
				Nampower.db.queued_spell_size = v
				queuedSpell:SetWidth(v)
				queuedSpell:SetHeight(v)
			end,
		},
		{
			type = "toggle",
			name = L["Allow dragging"],
			desc = L["Whether to allow interaction with the queued spell icon so you can move it around"],
			get = function()
				return Nampower.db.queued_spell_enable_mouse
			end,
			set = function(v)
				Nampower.db.queued_spell_enable_mouse = v
				queuedSpell:EnableMouse(v)
			end,
		},
		{
			type = "execute",
			name = L["Reset Position"],
			desc = L["Reset the position of the queued spell icon"],
			func = function()
				local scale = queuedSpell:GetEffectiveScale()
				queuedSpell:ClearAllPoints()
				queuedSpell:SetPoint("TOPLEFT", UIParent, "BOTTOMLEFT", 500 / scale, 500 / scale)
				saveQueuedSpellPosition()
			end,
		},
		{
			type = "execute",
			name = L["Show/Hide for positioning"],
			desc = L["Test the queued spell icon and position it to your liking"],
			func = function()
				if queuedSpell:IsVisible() then
					queuedSpell:Hide()
				else
					queuedSpell:Show()
				end
			end,
		},
	}),
	SPACER,
	cvarRange("NP_NameplateDistance", 5, 200, 1, L["Nameplate Distance"], L["The distance in yards to show nameplates"]),
	group(L["Chat Bubbles"], L["Chat bubble options"], {
		cvarToggle("ChatBubbles", L["Chat Bubbles (Say/Yell)"], L["Whether to enable chat bubbles for /say and /yell messages."]),
		cvarToggle("ChatBubblesParty", L["Chat Bubbles (Party)"], L["Whether to enable chat bubbles for /party messages."]),
		cvarToggle("NP_ChatBubblesWhisper", L["Chat Bubbles (Whisper)"], L["Whether to enable chat bubbles for /whisper messages."]),
		cvarToggle("NP_ChatBubblesRaid", L["Chat Bubbles (Raid)"], L["Whether to enable chat bubbles for /raid messages."]),
		cvarToggle("NP_ChatBubblesBattleground", L["Chat Bubbles (Battleground)"], L["Whether to enable chat bubbles for battleground messages."]),
		cvarRange("NP_ChatBubbleDistance", 5, 100, 1, L["Chat Bubble Distance"], L["The distance in yards to show chat bubbles"]),
	}),
})

-- The Ace versions of the addon before 5.0 kept the same keys in an AceDB-2.0 profile: "Default", unless the
-- player picked the character's ("char") or the realm's ("realm") profile. The saved variables hold only this
-- character, so there is one profile of each kind.
local function aceProfile(saved)
	local _, name = next(saved.currentProfile or {})
	name = name or "Default"
	if name == "char" or name == "realm" then
		for key, profile in pairs(saved.profiles) do
			if string.find(key, "^" .. name .. "/") then
				return profile
			end
		end
		return nil
	end
	return saved.profiles[name]
end

local function onLoad()
	if NampowerSettingsDB and NampowerSettingsDB.profiles then
		NampowerSettingsDB = aceProfile(NampowerSettingsDB) or {}
		NampowerSettingsDB.detachedTooltip = nil -- the Tablet library's state
	end
	NampowerSettingsDB = NampowerSettingsDB or {}
	for key, value in pairs(DEFAULTS) do
		if NampowerSettingsDB[key] == nil then
			NampowerSettingsDB[key] = value
		end
	end
	Nampower.db = NampowerSettingsDB

	queuedSpell:EnableMouse(Nampower.db.queued_spell_enable_mouse)

	-- set saved position and size
	local size = Nampower.db.queued_spell_size
	queuedSpell:ClearAllPoints()
	queuedSpell:SetPoint("TOPLEFT", UIParent, "BOTTOMLEFT", Nampower.db.queued_spell_posx, Nampower.db.queued_spell_posy)
	queuedSpell:SetWidth(size)
	queuedSpell:SetHeight(size)
	queuedSpell:Hide()

	-- if per character settings are enabled, apply them
	if Nampower.db.per_character_settings then
		applySavedSettings()
	end

	toggleEventListener()
end

events:RegisterEvent("ADDON_LOADED")
events:SetScript("OnEvent", function()
	if event == "SPELL_QUEUE_EVENT" then
		onSpellQueueEvent(arg1, arg2)
	elseif arg1 == "NampowerSettings" then
		this:UnregisterEvent("ADDON_LOADED")
		onLoad()
	end
end)
