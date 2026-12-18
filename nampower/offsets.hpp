/*
    Copyright (c) 2017-2023, namreeb (legal@namreeb.org)
    All rights reserved.

    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
    list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
    ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
    WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
    ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
    (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
    LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
    ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
    (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

    The views and conclusions contained in the software and documentation are those
    of the authors and should not be interpreted as representing official policies,
    either expressed or implied, of the FreeBSD Project.
*/

#pragma once

#include <cstdint>

enum class Offsets : std::uint32_t {

    // the client object manager (s_objectManager): null outside the world, and from when the client frees it at
    // logout or a world change, which is before PLAYER_LOGOUT fires
    ObjectManager = 0x00B41414,
    ClntObjMgrObjectPtr = 0x00468460,
    GetObjectPtr = 0x464870,
    GetActivePlayer = 0x468550,
    // +0 of the character record SetSelectedCharacterRecord (0x5ABD90) copies at Enter World, before the
    // interface loads: the GUID the client logs in with
    SelectedCharacterGuid = 0x00C27D80,
    CGlueMgr_DefaultServerLogin = 0x0046AFB0,
    SendUnitSignal = 0x00515e50,
    Language = 0xC0E080,
    SpellDb = 0xC0D780,
    CastingSpellId = 0xCECA88,
    AutoRepeatingSpellId = 0xCEAC30,
    SpellNeedsTargets = 0X00CECAC0,
    // the 256-byte pending cast record (benilla-re s_pendingCast): the source GUID, the caster GUID at +0x08,
    // the spell at +0x10, then the targets
    PendingSpellCast = 0x00CEAC48,
    PendingCastSpellId = 0x00CEAC58,
    BankGuid = 0X00BDD038,
    GetSpellSlotAndType = 0X004B3950,
    GetSpellSlotFromLua = 0X004B3EC0,
    OsGetAsyncTimeMs = 0X0042B790,
    NameplateDistanceSq = 0xC4D988, // float containing the distance squared ready to be pythagorean'd
    ChatBubbleDistanceSq = 0x00806798,

    ItemDBCache = 0xC0E2A0,

    CGSpellBook_mKnownSpells = 0xB700F0,
    CGSpellBook_mKnownPetSpells = 0XB6F098,
    CGSpellBook_CastSpell = 0x004b3300,

    CGActionBar_UseAction = 0x004E5EE0,
    GetSpellIdFromAction = 0x004E5A50,

    CancelSpell = 0x6E4940,
    CancelNextSwingSpells = 0x6E6F30,
    SpellDelayed = 0x6E74F0,
    SignalEvent = 0x703E50,
    SortSpellBook = 0x004B2FD0,
    SignalEventParam = 0x703F50,
    // CSimpleTop's per-frame render callback (__stdcall, bounds and elapsed): the UI layout pass and then the
    // strata walk. The HLAYER drain runs it once a frame under either graphics backend, in glue and in world.
    UIRenderRoot = 0x00764330,
    SpellGo = 0x006E7A70,
    SendCast = 0x6E54F0,
    SpellHistories = 0X00CECAEC,

    LockedTargetGuid = 0x00B4E2D8,
    OnSpriteRightClick = 0x00492820,
    CGGameUI_HandleObjectTrackChange = 0x00492890,
    CGGameUI_Target = 0X00493540,
    CGGameUI_ShowCombatFeedback = 0x00494600,
    CGUnit_C_HandleEnvironmentDamage = 0x00624f30,
    UnitCombatLogDamageShield = 0x0062ca20,

    MouseoverGuid = 0x00B4E2C8,
    // the GUID of the unit the interaction windows belong to
    InteractionTargetGuid = 0x00B4E2D0,

    CGGameUI_GetPartyMember = 0X004E81A0,
    CGGameUI_GetPartyMemberPet = 0X004E81D0,
    CGGameUI_GetRaidMember = 0X00491940,
    CGGameUI_GetRaidMemberPet = 0X00491960,
    CGGameUI_GetPartyOrRaidMember = 0x00496400,
    CGGameUI_GetPartyOrRaidPet = 0x00496420,


    SpellChannelStartHandler = 0x006E7550,
    SpellChannelUpdateHandler = 0x006E75F0,
    SpellFailedOtherHandler = 0X006E8E40,
    CastResultHandler = 0x006E7330,
    SpellStartHandler = 0x006E7640,
    PeriodicAuraLogHandler = 0X00626DD0,
    SpellNonMeleeDmgLogHandler = 0X005E85E0,
    SpellHealingLogHandler = 0x005E89C0,
    SpellEnergizeLogHandler = 0x005E8A90,
    ProcResistHandler = 0x006289A0,
    SpellLogMissHandler = 0x005E7E00,
    SpellOrDamageImmuneHandler = 0x005E8CA0,
    UnitCombatLogDispelled = 0x0062d480,

    Spell_C_CastSpell = 0x6E4B60,
    // pushes a spell as in flight over the saved slot, or pops the saved slot back for spell 0
    SetInFlightSpell = 0x006E4AD0,
    Spell_C_SpellFailed = 0x006E1A00,
    Spell_C_HandleTerrainClick = 0x006E60F0,
    Spell_C_CancelAura = 0x006E7040,
    Spell_C_TargetSpell = 0x006E5250,
    Spell_C_GetSpellCooldown = 0X006E2EA0,
    Spell_C_IsSpellUsable = 0X006E3D60,
    Spell_C_GetDuration = 0X006EA000,
    Spell_C_GetSpellModifierValues = 0x006e6b30,

    CVarLookup = 0x0063DEC0,
    CVar_Set = 0x0063DF50,
    RegisterCVar = 0X0063DB90,
    SLogFlush = 0x0065A970,
    CombatLogFileHandle = 0x00B50544,

    GetClientConnection = 0X005AB490,
    GetNetStats = 0X00537F20,
    ClientServices_Send = 0X005AB630,
    CDataStoreVtable = 0x007FF9E4,
    CDataStore_InternalDestroy = 0x00417BD0,
    CDataStore_PutUInt32 = 0x00418190,
    CDataStore_PutGuid = 0x00418370,
    CDataStore_GetUInt8 = 0x00418CB0,
    CDataStore_GetUInt16 = 0x00418DB0,
    CDataStore_GetUInt32 = 0x00418EB0,
    CDataStore_GetGuid = 0x004190B0,
    CDataStore_GetFloat = 0x00419130,
    CDataStore_GetPackGuid = 0x00642ED0,
    ReadSpellCastTargets = 0x007E4ED0,
    WalkInventory = 0x00622420,
    CountInventoryItemsByEntry = 0x00622130,

    Player_LoadScriptFunctions = 0x00490250,
    Glue_LoadScriptFunctions = 0x0046ABB0,
    FrameScript_RegisterFunction = 0x00704120,
    FrameScript_Object_RegisterScriptEvent = 0x00702140,
    FrameScript_CreateEvents = 0X00703D90,
    Framescript_SetEventCount = 0X007053B0,
    Framescript_EventObject_Count = 0x00CEEF64,
    Framescript_EventObject_Data = 0x00CEEF68,

    FrameScript_ExecuteFile = 0x00704BC0,

    // Existing script functions
    GetGUIDFromName = 0X00515970,
    Script_CastSpell = 0x004B42F0,
    Script_CastSpellByName = 0x004B4AB0,
    Script_SetRaidTarget = 0x004BBEC0,
    Script_SpellTargetUnit = 0x006E6D90,
    Script_RunScript = 0x0048B980,
    Script_SpellStopCasting = 0x006E6E80,

    SStrDupA = 0X0064A620,

    lua_type = 0X006F3400,
    lua_toboolean = 0x006F3660,
    lua_isstring = 0x006F3510,
    lua_isnumber = 0X006F34D0,
    lua_tostring = 0x006F3690,
    lua_tonumber = 0X006F3620,
    lua_pushnumber = 0X006F3810,
    lua_pushstring = 0X006F3890,
    lua_pushlstring = 0x006F3840,
    lua_strlen = 0x006F36E0,
    lua_pushnil = 0X006F37F0,
    FrameScript_ExecuteString = 0x00704CD0,
    AddChatLine = 0x0049A870,
    CGGameUI_AddErrorMessage = 0x004945B0,
    CGUnit_C_HasAttackTarget = 0x0060ECB0,
    CGUnit_C_KnowsSpell = 0x0060C740,
    CGUnit_C_IsPVPUI = 0x00605FF0,
    ItemObjectLink = 0x0052AE00,
    luaL_error = 0X006F4940,
    lua_settop = 0X006F3080,
    lua_newtable = 0x006F3C90,
    lua_settable = 0x006F3E20,
    lua_rawgeti = 0x006f3bc0,
    lua_touserdata = 0x006F3740,
    lua_gettop = 0x006F3070,
    luaL_ref = 0x006F5310,

    // the CInputControl singleton
    InputControl = 0x00BE1148,
    LastHardwareAction = 0X00CF0BC8,
    CInputControl_SetReleaseAction = 0x514810,
    CInputControl_SetCommands = 0x515090,

    RangeCheckSelected = 0x6E4440,

    WowSysMessageOutputInitialize = 0x00409040,

    UnitCombatParamFormat = 0x0084333c,
    StringParamFormat = 0X0082E280,


    CGBuffBar_UpdateDuration = 0x004E4390,

    CGUnit_C_AddChatBubble = 0x00608ac0,
    CGChat_GetChatColor = 0x0049e990,
    CGUnit_RemoveChatBubble = 0x00608c00,
    CGChatBubbleFrame_GetNewChatBubble = 0x004b1870,
    CGChatBubbleFrame_Initialize = 0x004b1600,
    OnChatMessagePatchCallSite = 0x0049DB9F,
    WorldFrame = 0x00b4b2bc,
    CGUnit_C_GetEquippedItemAtSlot = 0x005f0d60,
    CGBag_C_GetItemAtSlot = 0x006228a0,
    GetContainerGuid = 0x004f93e0,
    CanInspectUnit = 0x004944a0,
    CGUnit_C_NamePlateUpdateRaidTarget = 0x00608a90,
    NamePlateVtable = 0x0081DE50,
    CGUnit_C_OnAuraRemoved = 0x00612320,
    CGUnit_C_OnAuraAdded = 0x006123f0,
    CGUnit_C_OnAuraStacksChanged = 0x00612450,
    UnitCombatLogUnitDead = 0x0062c160,


    AttackRoundInfo_ReadPacket = 0x00625c60,


    CGItem_C_Use = 0x005D8D00,
    CGItem_C_GetInventoryArt = 0x005D88B0,
    IsAuraDisplayable = 0x00519860,
    AuraExpiryTimes = 0x00BC5F68,
    ClientDBStringLookup = 0x0053F810,
    CGItem_C_IsBound = 0x005DA2C0,

    // the client's WowClientDB stores of these DBC files
    SpellRangeDB = 0x00C0D794,
    SpellIconDB = 0x00C0D7E4,
    SpellCategoryDB = 0x00C0D85C,

    DBCache_ItemCacheDBGetRow = 0x0055BA30,

    InvalidFunctionPtrCheck = 0x0042A320,

    SetBaseCursorMode = 0x00523d20,
    SetCursorMode = 0x00523c20,

    CSimpleTop_OnKeyDown = 0x00765f10,
    CSimpleTop_OnKeyUp = 0x00765fd0,

    Region_GetName = 0x007a1390,


    CGRaidInfo_m_raidtargets = 0xB71368,
    // the player's talent tab count and the array of its tab records (s_talentTabCount, s_talentTabs)
    TalentTabCount = 0x00BDCD24,
    TalentTabs = 0x00BDCD28,
    // the script type ids FrameScript hands out, and the one of Region (s_regionTypeId), given on first use
    FrameScript_LastTypeId = 0x00CEEF6C,
    Region_TypeId = 0x00CF0C3C,
    CGRaidInfo_m_numRaidMembers = 0x00B713E0,
    CGPartyInfo_NumMembers = 0x004E86D0,

    CGPetInfo_SetPet = 0x004bc7e0,
    TogglePetSlotAutocast = 0x004bcbb0,
    SyncPetSlotToSpellArray = 0x004bd190,
    PressPetAction = 0x004bd1d0,
    SetPetReaction = 0x004bc940,
    CGTooltip_SetItem = 0x0052B650,
    SpellParserParseText = 0x005075F0,
    // the return addresses of the tooltip builders' calls of SpellParserParseText
    ExpandSpellTextReturnPassiveTalent = 0x0052B2FA,
    ExpandSpellTextReturnSpell = 0x0052F71C,
    ExpandSpellTextReturnItemSpell = 0x0052DA29,
    ExpandSpellTextReturnItemSetBonus = 0x0052E053,
    ExpandSpellTextReturnAura = 0x0052F95A,
    PetActionBarSlots = 0x00b71438,
    PetReactionMode = 0x00b71468,
    ActivePetGuid = 0x00b714a0,
    
    QuestLogEntries = 0x00BB71C0,
    QuestLogEntryCount = 0x00BB7478,
    QuestDialogGiverGuid = 0x00BE0810,
    QuestDialogState = 0x00BE0818,
    QuestDialogCurrentQuestId = 0x00BE081C,

    // the addon registry and file reads that embedded_addon.cpp serves the embedded NampowerSettings through
    FileRead = 0x00648620,
    FileExists = 0x00648A30,
    ScanAddOns = 0x0051C760,
    ParseAddOnToc = 0x0051C9B0,
    SMemAlloc = 0x006462E0,
};
