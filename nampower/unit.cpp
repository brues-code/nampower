//
// Created by pmacc on 2/19/2026.
//

#include "custom_events.hpp"
#include "main.hpp"
#include "offsets.hpp"
#include "game.hpp"
#include "helper.hpp"
#include "logging.hpp"
#include "registration.hpp"

namespace Nampower {
    constexpr const char *UNIT_PLAYER   = "player";
    constexpr const char *UNIT_PET      = "pet";
    constexpr const char *UNIT_TARGET   = "target";
    constexpr const char *UNIT_NPC      = "npc";
    constexpr const char *UNIT_MOUSEOVER = "mouseover";

    constexpr const char *UNIT_PARTY[4] = {
        "party1", "party2", "party3", "party4"
    };
    constexpr const char *UNIT_PARTYPET[4] = {
        "partypet1", "partypet2", "partypet3", "partypet4"
    };
    constexpr const char *UNIT_RAID[40] = {
        "raid1",  "raid2",  "raid3",  "raid4",  "raid5",
        "raid6",  "raid7",  "raid8",  "raid9",  "raid10",
        "raid11", "raid12", "raid13", "raid14", "raid15",
        "raid16", "raid17", "raid18", "raid19", "raid20",
        "raid21", "raid22", "raid23", "raid24", "raid25",
        "raid26", "raid27", "raid28", "raid29", "raid30",
        "raid31", "raid32", "raid33", "raid34", "raid35",
        "raid36", "raid37", "raid38", "raid39", "raid40"
    };
    constexpr const char *UNIT_RAIDPET[40] = {
        "raidpet1",  "raidpet2",  "raidpet3",  "raidpet4",  "raidpet5",
        "raidpet6",  "raidpet7",  "raidpet8",  "raidpet9",  "raidpet10",
        "raidpet11", "raidpet12", "raidpet13", "raidpet14", "raidpet15",
        "raidpet16", "raidpet17", "raidpet18", "raidpet19", "raidpet20",
        "raidpet21", "raidpet22", "raidpet23", "raidpet24", "raidpet25",
        "raidpet26", "raidpet27", "raidpet28", "raidpet29", "raidpet30",
        "raidpet31", "raidpet32", "raidpet33", "raidpet34", "raidpet35",
        "raidpet36", "raidpet37", "raidpet38", "raidpet39", "raidpet40"
    };

    struct UnitNames {
        uint64_t guid = 0;
        bool player = false;
        bool pet = false;
        bool target = false;
        bool npc = false;
        bool mouseover = false;
        int partyIndex = 0;     // 1-4 (party has no 5th slot), 0 = none
        int partyPetIndex = 0;  // 1-4, 0 = none
        int raidIndex = 0;      // 1-40, 0 = none
        int raidPetIndex = 0;   // 1-40, 0 = none
    };

    // the GUID of the party/raid member or its pet at index
    using CGGameUI_GetGroupMemberT = uint64_t (__fastcall *)(uint32_t index);

    using CGUnit_C_HandleEnvironmentDamageT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx, int dmgType, int damage, int absorb, int resist);
    using UnitCombatLogDamageShieldT = void (__fastcall *)(uint64_t *victimGuid, uint64_t *unitGuid, uint32_t damage, uint32_t spellSchool);

    using CGGameUI_ShowCombatFeedbackT = void (__fastcall *)(uint64_t *guid, const char *action, int damage, int school, int hitInfo);
    using SignalEventParamUnitCombatT  = int (__cdecl *)(uint32_t eventCode, const char *format, const char *unit, const char *action, const char *critIndicator, int damage, int school);

    SendUnitSignalT SendUnitSignalOriginal = nullptr;
    CGGameUI_ShowCombatFeedbackT CGGameUI_ShowCombatFeedbackOriginal = nullptr;
    CGUnit_C_HandleEnvironmentDamageT CGUnit_C_HandleEnvironmentDamageOriginal = nullptr;
    UnitCombatLogDamageShieldT UnitCombatLogDamageShieldOriginal = nullptr;

    namespace {
        UnitNames GetUnitNames(uint64_t guid) {
            UnitNames names;
            names.guid = guid;

            uint64_t playerGuid = game::ClntObjMgrGetActivePlayerGuid();
            if (playerGuid == 0) return names;

            uintptr_t *playerObj = game::GetObjectPtr(playerGuid);
            if (!playerObj) return names;

            names.player = guid == playerGuid;

            auto const petGuid = game::UnitGetPetGuid(playerObj);
            names.pet = petGuid != 0 && guid == petGuid;

            names.target = guid == game::GetCurrentTargetGuid();

            // party members (0-3, stored 1-indexed in struct)
            auto const GetPartyMember = reinterpret_cast<CGGameUI_GetGroupMemberT>(Offsets::CGGameUI_GetPartyMember);
            auto const GetPartyMemberPet = reinterpret_cast<CGGameUI_GetGroupMemberT>(
                Offsets::CGGameUI_GetPartyMemberPet);

            for (uint32_t i = 0; i < 4; i++) {
                if (guid == GetPartyMember(i)) {
                    names.partyIndex = static_cast<int>(i) + 1;
                    break;
                }
                if (guid == GetPartyMemberPet(i)) {
                    names.partyPetIndex = static_cast<int>(i) + 1;
                    break;
                }
            }

            // raid members (0-39, stored 1-indexed in struct). The roster lookups answer 0 from the member count on
            // (0x491940), so only the filled slots are searched, and none outside a raid.
            auto const GetRaidMember = reinterpret_cast<CGGameUI_GetGroupMemberT>(Offsets::CGGameUI_GetRaidMember);
            auto const GetRaidMemberPet = reinterpret_cast<CGGameUI_GetGroupMemberT>(
                Offsets::CGGameUI_GetRaidMemberPet);
            auto const raidMemberCount = *reinterpret_cast<uint32_t *>(Offsets::CGRaidInfo_m_numRaidMembers);

            for (uint32_t i = 0; i < raidMemberCount && i < 40; i++) {
                if (guid == GetRaidMember(i)) {
                    names.raidIndex = static_cast<int>(i) + 1;
                    break;
                }
                if (guid == GetRaidMemberPet(i)) {
                    names.raidPetIndex = static_cast<int>(i) + 1;
                    break;
                }
            }

            auto const npcGuid = *reinterpret_cast<uint64_t *>(Offsets::NpcGuidLow);
            names.npc = npcGuid != 0 && guid == npcGuid;

            auto const mouseoverGuid = *reinterpret_cast<uint64_t *>(Offsets::MouseoverGuidLow);
            names.mouseover = mouseoverGuid != 0 && guid == mouseoverGuid;

            return names;
        }

        // Calls signal(token) for each unit token that names the unit and that the NP_EnableUnitEvents* settings
        // let through. Like the client, player, pet, target and npc always pass.
        template<typename Signal>
        void ForEachUnitToken(const UnitNames &names, Signal signal) {
            if (names.player)
                signal(UNIT_PLAYER);
            if (names.pet)
                signal(UNIT_PET);
            if (names.target)
                signal(UNIT_TARGET);
            if (names.npc)
                signal(UNIT_NPC);
            if (names.mouseover && gUserSettings.enableUnitEventsMouseover)
                signal(UNIT_MOUSEOVER);
            if (names.partyIndex > 0 && gUserSettings.enableUnitEventsParty)
                signal(UNIT_PARTY[names.partyIndex - 1]);
            if (names.partyPetIndex > 0 && gUserSettings.enableUnitEventsParty && gUserSettings.enableUnitEventsPet)
                signal(UNIT_PARTYPET[names.partyPetIndex - 1]);
            if (names.raidIndex > 0 && gUserSettings.enableUnitEventsRaid)
                signal(UNIT_RAID[names.raidIndex - 1]);
            if (names.raidPetIndex > 0 && gUserSettings.enableUnitEventsRaid && gUserSettings.enableUnitEventsPet)
                signal(UNIT_RAIDPET[names.raidPetIndex - 1]);
        }

        // the nampower event that repeats a unit event with the unit's GUID, or Count for none
        CustomEvent GuidEventFor(uint32_t eventCode) {
            switch (eventCode) {
                case game::UNIT_PET:
                case game::UNIT_PET_02:
                    return CustomEvent::UNIT_PET_GUID;
                case game::UNIT_HEALTH:
                    return CustomEvent::UNIT_HEALTH_GUID;
                case game::UNIT_MANA:
                case game::UNIT_MANA1:
                case game::UNIT_MANA2:
                    return CustomEvent::UNIT_MANA_GUID;
                case game::UNIT_RAGE:
                    return CustomEvent::UNIT_RAGE_GUID;
                case game::UNIT_ENERGY:
                    return CustomEvent::UNIT_ENERGY_GUID;
                case game::UNIT_FLAGS:
                    return CustomEvent::UNIT_FLAGS_GUID;
                case game::UNIT_AURA:
                case game::UNIT_AURA_02:
                    return CustomEvent::UNIT_AURA_GUID;
                case game::UNIT_DYNAMIC_FLAGS:
                    return CustomEvent::UNIT_DYNAMIC_FLAGS_GUID;
                case game::UNIT_NAME_UPDATE:
                    return CustomEvent::UNIT_NAME_UPDATE_GUID;
                case game::UNIT_PORTRAIT_UPDATE:
                    return CustomEvent::UNIT_PORTRAIT_UPDATE_GUID;
                case game::UNIT_MODEL_CHANGED:
                    return CustomEvent::UNIT_MODEL_CHANGED_GUID;
                case game::UNIT_INVENTORY_CHANGED:
                    return CustomEvent::UNIT_INVENTORY_CHANGED_GUID;
                case game::PLAYER_GUILD_UPDATE:
                    return CustomEvent::PLAYER_GUILD_UPDATE_GUID;
                default:
                    return CustomEvent::Count;
            }
        }

        // NP_EnableUnitEventsGuidFiltering holds back the high-frequency events that cause spam in older addons
        // when signalled with a GUID: the unit events before UNIT_COMBAT (UNIT_AURA, UNIT_HEALTH, UNIT_MANA etc.)
        // and a few after it
        bool SignalsGuidToken(uint32_t eventCode) {
            if (!gUserSettings.enableUnitEventsGuid) {
                return false;
            }
            return !gUserSettings.enableUnitEventsGuidFiltering ||
                   !(eventCode < game::UNIT_COMBAT || eventCode == game::UNIT_NAME_UPDATE ||
                     eventCode == game::UNIT_PORTRAIT_UPDATE || eventCode == game::UNIT_INVENTORY_CHANGED ||
                     eventCode == game::PLAYER_GUILD_UPDATE);
        }

        void FireUnitGuidEvent(const UnitNames &names, CustomEvent event) {
            static constexpr char kGuidFormat[] = "%s%d%d%d%d%d%d";
            GuidString const guidStr{names.guid};
            FireCustomEvent(event, kGuidFormat,
                            guidStr.c_str(),
                            names.player ? 1 : 0,
                            names.target ? 1 : 0,
                            names.mouseover ? 1 : 0,
                            names.pet ? 1 : 0,
                            names.partyIndex,
                            names.raidIndex);
        }
    }

    // Replaces the client's unit signal, which fires the event once for each unit token naming the unit.
    void __fastcall SendUnitSignalHook(uint64_t *guid, uint32_t eventCode) {
        if (!guid || *guid == 0) return;

        // the roster search runs for every unit event in range, so skip it when no frame would hear the result
        auto const signalTokens = game::EventHasListeners(eventCode);
        auto const guidEvent = GuidEventFor(eventCode);
        auto const fireGuidEvent = guidEvent != CustomEvent::Count && CustomEventHasListeners(guidEvent);
        if (!signalTokens && !fireGuidEvent) return;

        auto const names = GetUnitNames(*guid);

        if (signalTokens) {
            auto const signalEvent = reinterpret_cast<SignalEventParamSingleStringT>(Offsets::SignalEventParam);
            auto const *format = reinterpret_cast<const char *>(Offsets::StringParamFormat);

            ForEachUnitToken(names, [&](const char *token) { signalEvent(eventCode, format, token); });
            if (SignalsGuidToken(eventCode)) {
                GuidString const guidStr{names.guid};
                signalEvent(eventCode, format, guidStr.c_str());
            }
        }

        if (fireGuidEvent) {
            FireUnitGuidEvent(names, guidEvent);
        }
    }

    // Replaces the client's combat feedback, which fires UNIT_COMBAT once for each unit token naming the unit.
    void __fastcall CGGameUI_ShowCombatFeedbackHook(uint64_t *guid,
                                         const char *action, int damage, int school, int hitInfo) {
        if (!guid || *guid == 0) return;

        auto const signalTokens = game::EventHasListeners(game::UNIT_COMBAT);
        auto const fireGuidEvent = CustomEventHasListeners(CustomEvent::UNIT_COMBAT_GUID);
        if (!signalTokens && !fireGuidEvent) return;

        auto const names = GetUnitNames(*guid);

        if (signalTokens) {
            // derive critIndicator string from hitInfo bitfield (mirrors WoW internal logic)
            auto lo = static_cast<uint8_t>(hitInfo);
            auto hi = static_cast<uint8_t>(hitInfo >> 8);
            const char *crit = "";
            if (damage > 0) {
                if (lo & 0x80) crit = "CRITICAL";
                else if (hi & 0x40) crit = "GLANCING";
                else if (hi & 0x80) crit = "CRUSHING";
            } else {
                if (lo & 0x20) crit = "ABSORB";
                else if (hi & 0x08) crit = "BLOCK";
                else if (lo & 0x40) crit = "RESIST";
            }

            auto const signalEvent = reinterpret_cast<SignalEventParamUnitCombatT>(Offsets::SignalEventParam);
            auto const *format = reinterpret_cast<const char *>(Offsets::UnitCombatParamFormat);
            ForEachUnitToken(names, [&](const char *token) {
                signalEvent(game::UNIT_COMBAT, format, token, action, crit, damage, school);
            });
        }

        if (fireGuidEvent) {
            static constexpr char kCombatGuidFormat[] = "%s%s%d%d%d%d%d%d";
            GuidString const guidStr{names.guid};
            FireCustomEvent(CustomEvent::UNIT_COMBAT_GUID, kCombatGuidFormat,
                             guidStr.c_str(),
                             action,
                             damage,
                             school,
                             hitInfo,
                             names.pet ? 1 : 0,
                             names.partyIndex,
                             names.raidIndex);
        }
    }

    void __fastcall CGUnit_C_HandleEnvironmentDamageHook(uintptr_t *unit, void *dummy_edx,
                                              int dmgType, int damage, int absorb, int resist) {
        auto const original = CGUnit_C_HandleEnvironmentDamageOriginal;
        original(unit, dummy_edx, dmgType, damage, absorb, resist);

        auto unitGuid = game::UnitGetGuid(unit);
        if (unitGuid == 0) return;

        static char format[] = "%s%d%d%d%d";
        GuidString const unitGuidStr{unitGuid};

        auto event = CustomEvent::ENVIRONMENTAL_DMG_OTHER;
        if (unitGuid == game::ClntObjMgrGetActivePlayerGuid())
            event = CustomEvent::ENVIRONMENTAL_DMG_SELF;

        FireCustomEvent(
            event,
            format,
            unitGuidStr.c_str(),
            dmgType,
            damage,
            absorb,
            resist);

    }

    void __fastcall UnitCombatLogDamageShieldHook(uint64_t *unitGuid, uint64_t *targetGuid,
                                        uint32_t damage, uint32_t spellSchool) {
        auto const original = UnitCombatLogDamageShieldOriginal;
        original(unitGuid, targetGuid, damage, spellSchool);

        if (!unitGuid || *unitGuid == 0) return;

        static char format[] = "%s%s%d%d";
        GuidString const unitGuidStr{*unitGuid};
        GuidString const targetGuidStr{targetGuid ? *targetGuid : 0};

        auto event = CustomEvent::DAMAGE_SHIELD_OTHER;
        if (*unitGuid == game::ClntObjMgrGetActivePlayerGuid())
            event = CustomEvent::DAMAGE_SHIELD_SELF;

        FireCustomEvent(
            event,
            format,
            unitGuidStr.c_str(),
            targetGuid ? targetGuidStr.c_str() : nullptr,
            damage,
            spellSchool);
    }

    const HookRegistration kHooks[] = {
        {Offsets::SendUnitSignal, &SendUnitSignalHook, &SendUnitSignalOriginal},
        {Offsets::CGGameUI_ShowCombatFeedback, &CGGameUI_ShowCombatFeedbackHook, &CGGameUI_ShowCombatFeedbackOriginal},
        {Offsets::CGUnit_C_HandleEnvironmentDamage, &CGUnit_C_HandleEnvironmentDamageHook, &CGUnit_C_HandleEnvironmentDamageOriginal},
        {Offsets::UnitCombatLogDamageShield, &UnitCombatLogDamageShieldHook, &UnitCombatLogDamageShieldOriginal},
    };
}
