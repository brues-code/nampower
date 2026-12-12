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

#include <cstddef>
#include <cstdint>

namespace game {
#pragma pack(push, 1)
    struct CVar {
        uint8_t unk0[0x1C];
        uint32_t m_flags;
        char *m_stringValue;
        float m_floatValue;
        int32_t m_intValue;
    };

    enum ItemClass {
        ITEM_CLASS_WEAPON = 2,
        ITEM_CLASS_ARMOR = 4,
        ITEM_CLASS_QUEST = 12,
    };

    enum InventoryType {
        INVTYPE_TRINKET = 12,
    };

    struct SpellRec {
        unsigned int Id;
        unsigned int School;
        unsigned int Category;
        unsigned int castUI;
        unsigned int Dispel;
        unsigned int Mechanic;
        unsigned int Attributes;
        unsigned int AttributesEx;
        unsigned int AttributesEx2;
        unsigned int AttributesEx3;
        unsigned int AttributesEx4;
        unsigned int Stances;
        unsigned int StancesNot;
        unsigned int Targets;
        unsigned int TargetCreatureType;
        unsigned int RequiresSpellFocus;
        unsigned int CasterAuraState;
        unsigned int TargetAuraState;
        unsigned int CastingTimeIndex;
        unsigned int RecoveryTime;
        unsigned int CategoryRecoveryTime;
        unsigned int InterruptFlags;
        unsigned int AuraInterruptFlags;
        unsigned int ChannelInterruptFlags;
        unsigned int procFlags;
        unsigned int procChance;
        unsigned int procCharges;
        unsigned int maxLevel;
        unsigned int baseLevel;
        unsigned int spellLevel;
        unsigned int DurationIndex;
        unsigned int powerType;
        unsigned int manaCost;
        unsigned int manaCostPerlevel;
        unsigned int manaPerSecond;
        unsigned int manaPerSecondPerLevel;
        unsigned int rangeIndex;
        float speed;
        unsigned int modalNextSpell;
        unsigned int StackAmount;
        unsigned int Totem[2];
        int Reagent[8];
        unsigned int ReagentCount[8];
        int EquippedItemClass;
        int EquippedItemSubClassMask;
        int EquippedItemInventoryTypeMask;
        unsigned int Effect[3];
        int EffectDieSides[3];
        unsigned int EffectBaseDice[3];
        float EffectDicePerLevel[3];
        float EffectRealPointsPerLevel[3];
        int EffectBasePoints[3];
        unsigned int EffectMechanic[3];
        unsigned int EffectImplicitTargetA[3];
        unsigned int EffectImplicitTargetB[3];
        unsigned int EffectRadiusIndex[3];
        unsigned int EffectApplyAuraName[3];
        unsigned int EffectAmplitude[3];
        float EffectMultipleValue[3];
        unsigned int EffectChainTarget[3];
        unsigned int EffectItemType[3];
        int EffectMiscValue[3];
        unsigned int EffectTriggerSpell[3];
        float EffectPointsPerComboPoint[3];
        unsigned int SpellVisual;
        unsigned int SpellVisual2;
        unsigned int SpellIconID;
        unsigned int activeIconID;
        unsigned int spellPriority;
        const char *Name[8];
        unsigned int SpellNameFlag;
        const char *Rank[8];
        unsigned int RankFlags;
        const char *Description[8];
        unsigned int DescriptionFlags;
        const char *ToolTip[8];
        unsigned int ToolTipFlags;
        unsigned int ManaCostPercentage;
        unsigned int StartRecoveryCategory;
        unsigned int StartRecoveryTime;
        unsigned int MaxTargetLevel;
        unsigned int SpellFamilyName;
        unsigned __int64 SpellFamilyFlags;
        unsigned int MaxAffectedTargets;
        unsigned int DmgClass;
        unsigned int PreventionType;
        unsigned int StanceBarOrder;
        float DmgMultiplier[3];
        unsigned int MinFactionId;
        unsigned int MinReputation;
        unsigned int RequiredAuraVision;
    };

    template<typename T>
    struct WowClientDB {
        T *m_records;
        uint32_t m_numRecords;
        T **m_recordsById;
        uint32_t m_maxId;
    };

    struct SpellCast {
        unsigned __int64 casterUnit;
        unsigned __int64 caster;
        int spellId;
        unsigned __int16 targets;
        unsigned __int16 unk;
        unsigned __int64 unitTarget;
        unsigned __int64 itemTarget;
    };

    struct SpellHistoryEntry {
        uint32_t field0_0x0;
        uint32_t field4_0x4;
        uint32_t spellID;
        uint32_t itemID;
        uint32_t recoveryStart;
        uint32_t recoveryTime;
        uint32_t category;
        uint32_t categoryRecoveryStart;
        uint32_t categoryRecoveryTime;
        bool onHold;
        uint8_t padding1;
        uint8_t padding2;
        uint8_t padding3;
        uint32_t startRecoveryCategory;
        uint32_t startRecoveryTime;
    };

    struct C3Vector {
        float x;
        float y;
        float z;
    };

    struct CTerrainClickEvent {
        C3Vector point;
        unsigned int button;
    };

    struct CGObjectData {
        uint64_t m_guid;
        uint32_t m_type;
        int m_entryID;
    };

    struct ItemEnchantment {
        int id;
        int duration;
        int charges;
    };

    enum ItemQualities {
        ITEM_QUALITY_UNCOMMON = 2, // GREEN
        ITEM_QUALITY_RARE = 3, // BLUE
        ITEM_QUALITY_EPIC = 4, // PURPLE
    };

    struct CGObject {
        void *vftable;
        uintptr_t *m_data;
        CGObjectData *m_obj;
    };

    struct ItemFields {
        uint64_t owner;
        uint64_t contained;
        uint64_t creator;
        uint64_t giftCreator;
        uint32_t stackCount;
        uint32_t duration;
        int32_t spellChargesRemaining[5]; // for some reason these are stored as negative values
        uint32_t flags;
        ItemEnchantment permEnchantmentSlot;
        ItemEnchantment tempEnchantmentSlot;
        ItemEnchantment maxInspectedEnchantmentSlot;
        ItemEnchantment propEnchantmentSlot0;
        ItemEnchantment propEnchantmentSlot1;
        ItemEnchantment propEnchantmentSlot2;
        ItemEnchantment propEnchantmentSlot3;
        uint32_t propertySeed;
        uint32_t randomPropertiesId;
        uint32_t itemTextId;
        uint32_t durability;
        uint32_t maxDurability;
    };

    struct CGItem_C {
        CGObject object;
        int32_t unknown[66];
        ItemFields *itemFields;
    };

    struct __declspec(align(4)) ItemStats_C {
        ItemClass m_class;
        int m_subclass;
        char *m_displayName[4]; // only index 0 is used and is already localized.  Other indexes are all null strings.
        int m_displayInfoID;
        int m_quality;
        int m_flags;
        int m_buyPrice;
        int m_sellPrice;
        InventoryType m_inventoryType;
        int m_allowableClass;
        int m_allowableRace;
        int m_itemLevel;
        int m_requiredLevel;
        int m_requiredSkill;
        int m_requiredSkillRank;
        int m_requiredSpell;
        int m_requiredHonorRank;
        int m_requiredCityRank;
        int m_requiredRep;
        int m_requiredRepRank;
        int m_maxCount;
        int m_stackable;
        int m_containerSlots;
        int m_bonusStat[10];
        int m_bonusAmount[10];
        float m_minDamage[5];
        float m_maxDamage[5];
        int m_damageType[5];
        int m_resistances[7];
        int m_delay;
        int m_ammoType;
        float m_rangedModRange;
        uint32_t m_spellID[5];
        int m_spellTrigger[5];
        int m_spellCharges[5];
        int m_spellCooldown[5];
        int m_spellCategory[5];
        int m_spellCategoryCooldown[5];
        int m_bonding;
        char *m_description;
        int m_pageText;
        int m_languageID;
        int m_pageMaterial;
        int m_startQuestID;
        int m_lockID;
        int m_material;
        int m_sheatheType;
        int m_randomProperty;
        int m_block;
        int m_itemSet;
        int m_maxDurability;
        int m_area;
        int m_map;
        int m_bagFamily;
    };
    // the item cache record (decoder 0x7C9640); the 1.12 item query has no duration
    static_assert(sizeof(ItemStats_C) == 0x1D4, "ItemStats_C must match the client's item record");
#pragma pack(pop)

    struct CGItem {
        uintptr_t *unkPtr;
        uint32_t unk;
        uint32_t itemId;
        uint32_t permanentEnchantId;
        uint32_t tempEnchantId;
        uint32_t unk2;
        uint32_t unk3;
        uint32_t unk4;
        uint32_t unk5;
        uint32_t unk6;
        uint32_t randomPropertiesId;
    };


    enum SpellEffects {
        SPELL_EFFECT_APPLY_AURA = 6,
        SPELL_EFFECT_CREATE_ITEM = 24,
        SPELL_EFFECT_OPEN_LOCK = 33,
        SPELL_EFFECT_APPLY_AREA_AURA_PARTY = 35,
        SPELL_EFFECT_SUMMON_GUARDIAN = 42,
        SPELL_EFFECT_TRADE_SKILL = 47,
        SPELL_EFFECT_TRANS_DOOR = 50,
        SPELL_EFFECT_ENCHANT_ITEM = 53,
        SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY = 54,
        SPELL_EFFECT_OPEN_LOCK_ITEM = 59,
        SPELL_EFFECT_ATTACK = 78,
        SPELL_EFFECT_APPLY_AREA_AURA_PET = 119,
        SPELL_EFFECT_APPLY_AREA_AURA_FRIEND = 128,
        SPELL_EFFECT_APPLY_AREA_AURA_ENEMY = 129,
        SPELL_EFFECT_APPLY_AREA_AURA_RAID = 132, // custom
    };


    enum SpellCastResult : std::uint8_t {
        SPELL_FAILED_CANT_DO_THAT_YET = 18, // 0x12
        SPELL_FAILED_DONT_REPORT = 23, // 0x17
        SPELL_FAILED_ERROR = 28, // 0x1C
        SPELL_FAILED_ITEM_NOT_READY = 40, // 0x28
        SPELL_FAILED_NOT_READY = 60, // 0x3C
        SPELL_FAILED_SPELL_IN_PROGRESS = 97, // 0x61
    };

    enum SpellAttributes {
        SPELL_ATTR_RANGED = 0x2,
        SPELL_ATTR_ON_NEXT_SWING_1 = 0x4,
        SPELL_ATTR_TRADESPELL = 0x20,
        SPELL_ATTR_ON_NEXT_SWING_2 = 0x400,
        SPELL_ATTR_DISABLED_WHILE_ACTIVE = 0x2000000,
    };

    enum SpellAttributesEx {
        SPELL_ATTR_EX_IS_CHANNELED = 0x00000004,
        SPELL_ATTR_EX_IS_SELF_CHANNELED = 0x00000040,
        SPELL_ATTR_EX_TOGGLE_FARSIGHT = 0x00002000,
    };

    enum SpellAttributesEx2 {
        SPELL_ATTR_EX2_AUTO_REPEAT = 0x00000020,
    };

    enum SpellAttributesEx3 {
        SPELL_ATTR_EX3_NO_CASTING_BAR_TEXT = 0x00000004,
    };

    // the trigger of an item spell (ItemStats_C::m_spellTrigger)
    enum ItemSpellTrigger {
        ITEM_SPELLTRIGGER_ON_USE = 0,
    };

    enum SpellTarget {
        TARGET_NONE = 0,
        TARGET_UNIT_CASTER = 1,
        TARGET_UNIT_ENEMY_NEAR_CASTER = 2,
        TARGET_UNIT_ENEMY = 6,
        TARGET_PLAYER_NYI = 11,
        TARGET_PLAYER_FRIEND_NYI = 14,
        TARGET_ENUM_UNITS_ENEMY_AOE_AT_SRC_LOC = 15,
        TARGET_ENUM_UNITS_ENEMY_AOE_AT_DEST_LOC = 16,
        TARGET_UNIT_FRIEND = 21,
        TARGET_GAMEOBJECT = 23,
        TARGET_ENUM_UNITS_ENEMY_IN_CONE_24 = 24,
        TARGET_UNIT = 25,
        TARGET_LOCKED = 26,
        TARGET_UNIT_CASTER_MASTER = 27,
        TARGET_ENUM_UNITS_ENEMY_AOE_AT_DYNOBJ_LOC = 28,
        TARGET_UNIT_PARTY = 35,
        TARGET_ENUM_UNITS_ENEMY_WITHIN_CASTER_RANGE = 36, // TODO: only used with dest-effects - reinvestigate naming
        TARGET_UNIT_FRIEND_CHAIN_HEAL = 45,
        TARGET_ENUM_UNITS_ENEMY_IN_CONE_54 = 54,
        TARGET_UNIT_RAID = 57,
        TARGET_UNIT_RAID_AND_CLASS = 61,
    };

    enum SpellMissInfo {
        SPELL_MISS_RESIST = 2,
        SPELL_MISS_IMMUNE = 7,
        SPELL_MISS_REFLECT = 11
    };

    // SpellEntry::Targets
    enum SpellCastTargetFlags {
        TARGET_FLAG_UNIT = 0x00000002, // pguid
        TARGET_FLAG_SOURCE_LOCATION = 0x00000020, // 3 float
        TARGET_FLAG_DEST_LOCATION = 0x00000040, // 3 float
        TARGET_FLAG_PVP_CORPSE = 0x00000200, // pguid
        TARGET_FLAG_OBJECT = 0x00000800, // pguid, 0 spells
        TARGET_FLAG_CORPSE = 0x00008000, // pguid, resurrection spells
    };

    constexpr uint32_t UnitActionButtonType(uint32_t x) { return (x & 0xFF000000u) >> 24; }

    enum Events : std::uint32_t {
        UNIT_PET = 0u,
        UNIT_PET_02 = 2u,
        UNIT_HEALTH = 16u,
        UNIT_MANA = 17u,
        UNIT_RAGE = 18u,
        UNIT_ENERGY = 20u,
        UNIT_FLAGS = 40u,
        UNIT_AURA = 41u,
        UNIT_AURA_02 = 107u,
        UNIT_DYNAMIC_FLAGS = 137u,
        UNIT_MANA1 = 167,
        UNIT_MANA2 = 174,
        UNIT_COMBAT = 182,
        UNIT_NAME_UPDATE = 183,
        UNIT_PORTRAIT_UPDATE = 184,
        UNIT_MODEL_CHANGED = 185,
        UNIT_INVENTORY_CHANGED = 186,
        PLAYER_GUILD_UPDATE = 345,
        PET_BAR_UPDATE = 353,
        RAID_TARGET_UPDATE = 537,
    };

    typedef enum CHAT_COMMAND_ID {
        CHAT_CMD_RAID = 0x02,
        CHAT_CMD_WHISPER = 0x06,
        CHAT_CMD_WHISPER_INFORM = 0x07,
        CHAT_CMD_SYSTEM = 0x0A,
        CHAT_CMD_RAID_LEADER = 0x57,
        CHAT_CMD_RAID_WARNING = 0x58,
        CHAT_CMD_BATTLEGROUND = 0x5C,
        CHAT_CMD_BATTLEGROUND_LEADER = 0x5D,
    } CHAT_COMMAND_ID;

    enum TypeMask {
        TYPEMASK_ITEM = 0x2,
        TYPEMASK_CONTAINER = 0x4,
        TYPEMASK_UNIT = 0x8,
        TYPEMASK_PLAYER = 0x10,
        TYPEMASK_CORPSE = 0x80,
    };

    // SpellRec::EffectApplyAuraName, the aura an effect applies
    enum AuraType {
        SPELL_AURA_PERIODIC_DAMAGE = 3,
        SPELL_AURA_PERIODIC_HEAL = 8,
        SPELL_AURA_OBS_MOD_HEALTH = 20,
        SPELL_AURA_OBS_MOD_MANA = 21,
        SPELL_AURA_PERIODIC_ENERGIZE = 24,
        SPELL_AURA_PERIODIC_MANA_LEECH = 64,
        SPELL_AURA_MOUNTED = 78,
        SPELL_AURA_PERIODIC_DAMAGE_PERCENT = 89,
    };

    // the number of SpellModOp values
    constexpr int MAX_SPELLMOD = 29;

    enum MovementFlags : uint32_t {
        MOVEFLAG_FORWARD = 0x00000001,
        MOVEFLAG_BACKWARD = 0x00000002,
        MOVEFLAG_STRAFE_LEFT = 0x00000004,
        MOVEFLAG_STRAFE_RIGHT = 0x00000008,
        MOVEFLAG_PITCH_UP = 0x00000040,
        MOVEFLAG_PITCH_DOWN = 0x00000080,
        MOVEFLAG_ROOT = 0x00001000,
        MOVEFLAG_JUMPING = 0x00002000,
        MOVEFLAG_FALLINGFAR = 0x00004000,
        MOVEFLAG_SWIMMING = 0x00200000,
        MOVEFLAG_SPLINE_ELEVATION = 0x04000000,
    };

    constexpr uint32_t UNIT_FLAG_IN_COMBAT = 0x00080000;

    typedef struct UnitFields {
        uint64_t charm; // Size:2
        uint64_t summon; // Size:2
        uint64_t charmedBy; // Size:2
        uint64_t summonedBy; // Size:2
        uint64_t createdBy; // Size:2
        uint64_t target; // Size:2
        uint64_t persuaded; // Size:2
        uint64_t channelObject; // Size:2
        uint32_t health; // Size:1
        uint32_t power1; // Size:1
        uint32_t power2; // Size:1
        uint32_t power3; // Size:1
        uint32_t power4; // Size:1
        uint32_t power5; // Size:1
        uint32_t maxHealth; // Size:1
        uint32_t maxPower1; // Size:1
        uint32_t maxPower2; // Size:1
        uint32_t maxPower3; // Size:1
        uint32_t maxPower4; // Size:1
        uint32_t maxPower5; // Size:1
        uint32_t level; // Size:1
        uint32_t factionTemplate; // Size:1
        uint32_t bytes0; // Size:1
        uint32_t virtualItemDisplay[3]; // Size:3
        uint32_t virtualItemInfo[6]; // Size:6
        uint32_t flags; // Size:1
        uint32_t aura[48]; // Size:48
        uint32_t auraFlags[6]; // Size:6
        uint8_t auraLevels[48]; // Size:48
        uint8_t auraApplications[48]; // Size:48
        uint32_t auraState; // Size:1
        uint32_t baseAttackTime; // Size:1
        uint32_t offhandAttackTime; // Size:1
        uint32_t rangedAttackTime; // Size:1
        float boundingRadius; // Size:1
        float combatReach; // Size:1
        uint32_t displayId; // Size:1
        uint32_t nativeDisplayId; // Size:1
        uint32_t mountDisplayId; // Size:1
        float minDamage; // Size:1
        float maxDamage; // Size:1
        float minOffhandDamage; // Size:1
        float maxOffhandDamage; // Size:1
        uint32_t bytes1; // Size:1
        uint32_t petNumber; // Size:1
        uint32_t petNameTimestamp; // Size:1
        uint32_t petExperience; // Size:1
        uint32_t petNextLevelExp; // Size:1
        uint32_t dynamicFlags; // Size:1
        uint32_t channelSpell; // Size:1
        float modCastSpeed; // Size:1 (Float in 1.12+)
        uint32_t createdBySpell; // Size:1
        uint32_t npcFlags; // Size:1
        uint32_t npcEmoteState; // Size:1
        uint32_t trainingPoints; // Size:1
        uint32_t stat0; // Size:1
        uint32_t stat1; // Size:1
        uint32_t stat2; // Size:1
        uint32_t stat3; // Size:1
        uint32_t stat4; // Size:1
        uint32_t resistances[7]; // Size:7
        uint32_t baseMana; // Size:1
        uint32_t baseHealth; // Size:1
        uint32_t bytes2; // Size:1
        uint32_t attackPower; // Size:1
        uint32_t attackPowerMods; // Size:1
        float attackPowerMultiplier; // Size:1
        uint32_t rangedAttackPower; // Size:1
        uint32_t rangedAttackPowerMods; // Size:1
        float rangedAttackPowerMultiplier; // Size:1
        float minRangedDamage; // Size:1
        float maxRangedDamage; // Size:1
        float powerCostModifier[7]; // Size:7
        float powerCostMultiplier[7]; // Size:7
    } UnitFields;

    // sizeof = 0xC8 (200 bytes); the member record that holds it is 0x148
    struct CGPartyMemberPetInfo {
        /* 0x000 */ uint64_t guid;                // flag 0x000800
        /* 0x008 */ char     name[80];            // flag 0x001000 — null-terminated, max 0x50 chars
        /* 0x058 */ uint8_t  powerType;           // flag 0x010000
        /* 0x059 */ uint8_t  _pad;
        /* 0x05A */ uint16_t displayId;           // flag 0x002000
        /* 0x05C */ uint16_t health;              // flag 0x004000
        /* 0x05E */ uint16_t maxHealth;           // flag 0x008000
        /* 0x060 */ uint16_t power;               // flag 0x020000
        /* 0x062 */ uint16_t maxPower;            // flag 0x040000
        /* 0x064 */ uint16_t aura[48];            // flags 0x080000/0x100000 — slots 0-31 positive, 32-47 negative
        /* 0x0C4 */ uint16_t _auraPad[2];         // unused padding
    };

    struct CGPartyMemberInfo
    {
        /* 0x000 */ uint64_t guid;                 // flag 0x000000 — member GUID
        /* 0x008 */ uint8_t  status;               // flag 0x000001 — MEMBER_STATUS_* bitmask; client ORs 0x20 if map pos visible
        /* 0x009 */ uint8_t  powerType;            // flag 0x000008
        /* 0x00A */ uint16_t health;               // flag 0x000002
        /* 0x00C */ uint16_t maxHealth;            // flag 0x000004
        /* 0x00E */ uint16_t power;                // flag 0x000010
        /* 0x010 */ uint16_t maxPower;             // flag 0x000020
        /* 0x012 */ uint16_t level;                // flag 0x000040
        /* 0x014 */ uint16_t zoneId;               // flag 0x000080
        /* 0x016 */ int16_t  posX;                 // flag 0x000100
        /* 0x018 */ int16_t  posY;                 // flag 0x000100
        /* 0x01A */ uint16_t aura[48];             // flags 0x000200/0x000400 — spell ID per slot, 0 = empty; slots 0-31 positive, 32-47 negative
        /* 0x07A */ uint16_t _auraPad[3];          // unused padding
        /* 0x080 */ CGPartyMemberPetInfo pet;
    };
    static_assert(sizeof(CGPartyMemberPetInfo) == 0xC8, "CGPartyMemberPetInfo size");
    static_assert(sizeof(CGPartyMemberInfo) == 0x148, "CGPartyMemberInfo size");

    CGPartyMemberInfo *GetPartyOrRaidMemberInfo(uint64_t guid);
    CGPartyMemberPetInfo *GetPartyOrRaidPetInfo(uint64_t guid);

    // False outside the world, including while PLAYER_LOGOUT runs: no object can be looked up
    bool ObjectManagerExists();

    // the object a GUID names, or nullptr, also without an object manager
    uintptr_t *GetObjectPtr(std::uint64_t guid);

    // True when at least one frame is registered for the event
    bool EventHasListeners(uint32_t eventCode);

    std::uint32_t GetCastTime(void *unit, uint32_t spellId);

    // the duration at the player's level, with the player's duration modifiers unless ignoreModifiers
    int GetSpellDuration(const SpellRec *spellRec, bool ignoreModifiers);

    const SpellRec *GetSpellInfo(uint32_t spellId);

    // The record of id in one of the client's DBC stores, or nullptr for an id out of range or without a record
    template<typename T, typename Address>
    const T *GetDbRecord(Address dbAddress, uint32_t id) {
        auto const db = reinterpret_cast<const WowClientDB<T> *>(dbAddress);
        return id <= db->m_maxId ? db->m_recordsById[id] : nullptr;
    }

    uint32_t GetItemId(CGItem_C *item);

    uintptr_t *GetPlayerInventoryPtr(uintptr_t *playerUnit);

    const char *GetSpellName(uint32_t spellId);

    std::uint64_t ClntObjMgrGetActivePlayerGuid();

    // The local player's GUID also before the player object loads (addon load on the first login), from the
    // character being entered; the player object itself may still be missing.
    std::uint64_t GetPlayerGuid();

    // the active player's object, or nullptr before it loads
    uintptr_t *GetActivePlayerUnit();

    // the index of the client's locale in a record's localized strings
    uint32_t GetLanguage();

    UnitFields *GetActivePlayerUnitFields();

    std::uint64_t GetCurrentTargetGuid();

    uintptr_t *ClntObjMgrObjectPtr(TypeMask typeMask, std::uint64_t guid);

    uint64_t UnitGetGuid(uintptr_t *unit);

    C3Vector UnitGetPosition(uintptr_t *unit);

    // the unit's fields, or nullptr for a null unit
    UnitFields *GetUnitFields(uintptr_t *unit);

    // the player's fields (PLAYER_* in the update fields), or nullptr for a null player unit
    uint8_t *GetPlayerFields(uintptr_t *playerUnit);

    // byte offsets of player fields in the block GetPlayerFields returns
    constexpr size_t PLAYER_FIELD_MOD_DAMAGE_DONE_POS = 0x0FD4; // a uint32 for each of the 7 schools
    constexpr size_t PLAYER_FIELD_MOD_DAMAGE_DONE_NEG = 0x0FF0; // a uint32 for each of the 7 schools
    constexpr size_t PLAYER_AMMO_ID = 0x102C;

    // the unit's movement flags (MOVEFLAG_*), or 0 for a null unit
    uint32_t UnitGetMovementFlags(uintptr_t *unit);

    float UnitGetCombatReach(uintptr_t *unit);

    // The spell whose precast visual the unit shows (+0xC8C), 0 for none. The client sets it when it plays a
    // precast visual (0x60D020) and clears it when that spell ends (0x60D040).
    uint32_t UnitGetPrecastSpellId(uintptr_t *unit);

    uint64_t UnitGetTargetGuid(uintptr_t *unit);

    uint64_t UnitGetPetGuid(uintptr_t *unit);

    uint64_t UnitGetOwnerGuidForGuid(uint64_t guid);

    uint64_t UnitGetTargetGuidForGuid(uint64_t guid);

    uint64_t UnitGetPetGuidForGuid(uint64_t guid);

    // Whether the interface shows the unit as PvP flagged (CGUnit_C::IsPVPUI, as UnitIsPVP): by its charmer's or
    // creator's flag when it has one, never with UNIT_FLAG 0x100, else by its own
    bool UnitIsPvpUi(uintptr_t *unit);

    bool UnitIsInCombat(uintptr_t *unit);

    bool UnitIsBuffCapped(uintptr_t *unit);

    bool UnitIsDebuffCapped(uintptr_t *unit);

    uint32_t UnitGetMountDisplayId(uintptr_t *unit);

    uint64_t GetCorpseOwner(uintptr_t *corpse);
}
