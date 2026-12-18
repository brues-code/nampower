//
// Created by pmacc on 2/19/2026.
//

#include "custom_events.hpp"
#include "main.hpp"
#include "offsets.hpp"
#include "game.hpp"
#include "helper.hpp"
#include "registration.hpp"

namespace Nampower {
    using SignalEventParamSingleStringT = int (__cdecl *)(uint32_t eventCode, const char *format, const char *str);
    using SendUnitSignalT = void (__fastcall *)(uint64_t *guid, uint32_t eventCode);

    struct UnitNames {
        uint64_t guid = 0;
        bool player = false;
        bool pet = false;
        bool target = false;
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

    SendUnitSignalT SendUnitSignalOriginal = nullptr;
    CGGameUI_ShowCombatFeedbackT CGGameUI_ShowCombatFeedbackOriginal = nullptr;
    CGUnit_C_HandleEnvironmentDamageT CGUnit_C_HandleEnvironmentDamageOriginal = nullptr;
    UnitCombatLogDamageShieldT UnitCombatLogDamageShieldOriginal = nullptr;

    namespace {
        UnitNames GetUnitNames(uint64_t guid) {
            UnitNames names;
            names.guid = guid;

            uint64_t playerGuid = game::ClntObjMgrGetActivePlayerGuid();
            uintptr_t *playerObj = game::GetActivePlayerUnit();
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

            auto const mouseoverGuid = *reinterpret_cast<uint64_t *>(Offsets::MouseoverGuid);
            names.mouseover = mouseoverGuid != 0 && guid == mouseoverGuid;

            return names;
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
            GuidString const guidStr{names.guid};
            FireCustomEvent(event, guidStr.c_str(),
                            names.player ? 1 : 0,
                            names.target ? 1 : 0,
                            names.mouseover ? 1 : 0,
                            names.pet ? 1 : 0,
                            names.partyIndex,
                            names.raidIndex);
        }
    }

    // Adds to the client's unit signal, which fires the event once for each unit token naming the unit: the event
    // once more with the unit's GUID string as its token, and the event's UNIT_*_GUID form, which fires once per unit
    void __fastcall SendUnitSignalHook(uint64_t *guid, uint32_t eventCode) {
        if (!guid || *guid == 0) return;

        SendUnitSignalOriginal(guid, eventCode);

        if (SignalsGuidToken(eventCode) && game::EventHasListeners(eventCode)) {
            auto const signalEvent = reinterpret_cast<SignalEventParamSingleStringT>(Offsets::SignalEventParam);
            auto const *format = reinterpret_cast<const char *>(Offsets::StringParamFormat);
            GuidString const guidStr{*guid};
            signalEvent(eventCode, format, guidStr.c_str());
        }

        // the roster search runs for every unit event in range, so skip it when no frame would hear the result
        auto const guidEvent = GuidEventFor(eventCode);
        if (guidEvent != CustomEvent::Count && CustomEventHasListeners(guidEvent)) {
            FireUnitGuidEvent(GetUnitNames(*guid), guidEvent);
        }
    }

    // Adds UNIT_COMBAT_GUID, once per unit, to the client's combat feedback, which fires UNIT_COMBAT once for each
    // unit token naming the unit
    void __fastcall CGGameUI_ShowCombatFeedbackHook(uint64_t *guid,
                                         const char *action, int damage, int school, int hitInfo) {
        if (!guid || *guid == 0) return;

        CGGameUI_ShowCombatFeedbackOriginal(guid, action, damage, school, hitInfo);

        if (!CustomEventHasListeners(CustomEvent::UNIT_COMBAT_GUID)) return;

        auto const names = GetUnitNames(*guid);
        GuidString const guidStr{names.guid};
        FireCustomEvent(CustomEvent::UNIT_COMBAT_GUID, guidStr.c_str(),
                        action,
                        damage,
                        school,
                        hitInfo,
                        names.pet ? 1 : 0,
                        names.partyIndex,
                        names.raidIndex);
    }

    void __fastcall CGUnit_C_HandleEnvironmentDamageHook(uintptr_t *unit, void *dummy_edx,
                                              int dmgType, int damage, int absorb, int resist) {
        auto const original = CGUnit_C_HandleEnvironmentDamageOriginal;
        original(unit, dummy_edx, dmgType, damage, absorb, resist);

        auto unitGuid = game::UnitGetGuid(unit);
        if (unitGuid == 0) return;

        GuidString const unitGuidStr{unitGuid};

        auto const event = SelfOrOther(unitGuid, CustomEvent::ENVIRONMENTAL_DMG_SELF,
                                       CustomEvent::ENVIRONMENTAL_DMG_OTHER);

        FireCustomEvent(
            event,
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

        GuidString const unitGuidStr{*unitGuid};
        GuidString const targetGuidStr{targetGuid ? *targetGuid : 0};

        auto const event = SelfOrOther(*unitGuid, CustomEvent::DAMAGE_SHIELD_SELF, CustomEvent::DAMAGE_SHIELD_OTHER);

        FireCustomEvent(
            event,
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
