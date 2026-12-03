//
// Created by pmacc on 3/1/2026.
//

#include "main.hpp"

#include "game.hpp"
#include "helper.hpp"
#include "logging.hpp"
#include "offsets.hpp"
#include "registration.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <string>

namespace Nampower {
    using CGPetInfo_SetPetT = void (__fastcall *)(void *thisptr, void *dummy_edx, uint32_t guid1, uint32_t guid2);
    using TogglePetSlotAutocastT = void (__fastcall *)(uint32_t slot);
    // copies a pet bar slot word into the raw pet spell array, to the entry with the same spell
    using SyncPetSlotToSpellArrayT = void (__fastcall *)(uint32_t *slotWord);
    using PressPetActionT = void (__fastcall *)(uint32_t *action, uint64_t *target);
    // sets the reaction byte of the pet mode word and signals PET_BAR_UPDATE
    using SetPetReactionT = void (__fastcall *)(uint32_t reaction);
    // CVar::Set (0x63DF50); returns 1
    using CVarSetT = uint32_t (__thiscall *)(game::CVar *cvar, const char *text, uint8_t apply, uint8_t setReset,
                                            uint8_t setDefault, uint8_t force);

    CGPetInfo_SetPetT CGPetInfo_SetPetOriginal = nullptr;
    TogglePetSlotAutocastT TogglePetSlotAutocastOriginal = nullptr;
    PressPetActionT PressPetActionOriginal = nullptr;

    // a pet bar slot word: bit 31 marks an autocastable spell, bit 30 its autocast being on
    constexpr uint32_t kAutocastableBit = 0x80000000;
    constexpr uint32_t kAutocastOnBit = 0x40000000;
    constexpr uint32_t kReactionActionType = 6;
    constexpr uint32_t kPetBarSlots = 10;
    // the saved data's key for the reaction, one past the bar slots that key the autocast states
    constexpr uint32_t kReactionKey = kPetBarSlots;
    constexpr uint32_t kFelguardDisplayId = 7970;
    constexpr uint32_t kDoomguardDisplayId = 1912;
    constexpr uint32_t kInfernalDisplayId = 169;

    uint32_t *PetBar() {
        return reinterpret_cast<uint32_t *>(Offsets::PetActionBarSlots);
    }

    uint64_t GetActivePetGuid() {
        return *reinterpret_cast<uint64_t *>(Offsets::ActivePetGuid);
    }

    uint32_t GetActivePetDisplayId() {
        auto const activePetGuid = GetActivePetGuid();
        auto const unitFields = activePetGuid ? game::GetUnitFields(game::GetObjectPtr(activePetGuid)) : nullptr;
        return unitFields ? unitFields->displayId : 0;
    }

    const char *GetAutocastCvarNameForDisplayId(uint32_t displayId) {
        if (displayId == kFelguardDisplayId) {
            return "NP_FelguardAutocastData";
        }
        if (displayId == kDoomguardDisplayId) {
            return "NP_DoomguardAutocastData";
        }
        if (displayId == kInfernalDisplayId) {
            return "NP_InfernalAutocastData";
        }
        return nullptr;
    }

    // A greater demon's saved data, by key: a bar slot's autocast state (1 on, 0 off) under its slot, the reaction
    // under kReactionKey, -1 for nothing saved. Its CVar holds it as "key:value" pairs joined with commas. Nampower
    // 4.x saved whole pet bar words instead: an autocastable slot's word under its slot, and a reaction button's
    // word under 7, 8 or 9. Their high bits tell them apart from the states and reactions, which are 0 to 2.
    using AutocastData = std::array<int32_t, kReactionKey + 1>;

    void SetAutocastDataValue(AutocastData &data, uint32_t key, uint32_t value) {
        if ((value & kAutocastableBit) != 0) {
            data[key] = (value & kAutocastOnBit) != 0 ? 1 : 0;
        } else if ((game::UnitActionButtonType(value) & 0x3F) == kReactionActionType) {
            data[kReactionKey] = static_cast<int32_t>(value & 0xFF);
        } else {
            data[key] = static_cast<int32_t>(value);
        }
    }

    game::CVar *LookupCvar(const char *name) {
        return reinterpret_cast<CVarLookupT>(Offsets::CVarLookup)(name);
    }

    AutocastData ReadAutocastData(const char *cvarName) {
        AutocastData data;
        data.fill(-1);
        auto const cvar = LookupCvar(cvarName);
        for (const char *p = cvar ? cvar->m_stringValue : nullptr; p && *p; p = std::strchr(p, ',')) {
            if (*p == ',') {
                ++p;
            }
            char *end;
            auto const key = std::strtoul(p, &end, 10);
            if (end != p && *end == ':') {
                p = end + 1;
                auto const value = std::strtoul(p, &end, 10);
                if (end != p && (*end == ',' || *end == '\0') && key < data.size()) {
                    SetAutocastDataValue(data, key, value);
                }
            }
        }
        return data;
    }

    // Saves value under key in the active greater demon's data: a bar slot's autocast state (1 on, 0 off) or
    // the reaction under kReactionKey
    void SaveGreaterDemonPreference(uint32_t key, uint32_t value) {
        const char *cvarName = GetAutocastCvarNameForDisplayId(GetActivePetDisplayId());
        if (!cvarName) {
            return;
        }

        auto data = ReadAutocastData(cvarName);
        data[key] = static_cast<int32_t>(value);

        std::string serialized;
        for (size_t i = 0; i < data.size(); ++i) {
            if (data[i] >= 0) {
                serialized += (serialized.empty() ? "" : ",") + std::to_string(i) + ":" + std::to_string(data[i]);
            }
        }
        // as Lua SetCVar sets it: through its callback, marking the config for saving
        if (auto const cvar = LookupCvar(cvarName)) {
            reinterpret_cast<CVarSetT>(Offsets::CVar_Set)(cvar, serialized.c_str(), 1, 0, 0, 1);
        }

        DEBUG_LOG("Saved " << cvarName << "=" << serialized << " (key=" << key << ", value=" << value << ")");
    }

    // Puts an autocastable slot's autocast in the saved state as the client's toggle does: the word stored with
    // the bit set or cleared, copied into the raw spell array and sent as CMSG_PET_SET_ACTION
    void RestoreSlotAutocast(uint64_t petGuid, uint32_t slot, bool on) {
        auto &word = PetBar()[slot];
        if ((word & kAutocastableBit) == 0 || ((word & kAutocastOnBit) != 0) == on) {
            return;
        }

        word = on ? word | kAutocastOnBit : word & ~kAutocastOnBit;
        reinterpret_cast<SyncPetSlotToSpellArrayT>(Offsets::SyncPetSlotToSpellArray)(&word);

        constexpr uint32_t CMSG_PET_SET_ACTION = 0x174;
        CDataStore dataStore;
        dataStore.Put(CMSG_PET_SET_ACTION);
        dataStore.Put(petGuid);
        dataStore.Put(slot);
        dataStore.Put(word);
        dataStore.Send();
    }

    // Sets the reaction as a press of its pet bar button does: the mode byte, then CMSG_PET_ACTION
    void RestoreReaction(uint64_t petGuid, uint32_t reaction) {
        reinterpret_cast<SetPetReactionT>(Offsets::SetPetReaction)(reaction);

        constexpr uint32_t CMSG_PET_ACTION = 0x175;
        CDataStore dataStore;
        dataStore.Put(CMSG_PET_ACTION);
        dataStore.Put(petGuid);
        dataStore.Put((kReactionActionType << 24) | reaction);
        dataStore.Put(uint64_t(0));
        dataStore.Send();
    }

    void RestoreGreaterDemonAutocastPreferences() {
        uint32_t displayId = GetActivePetDisplayId();
        const char *cvarName = GetAutocastCvarNameForDisplayId(displayId);
        if (!cvarName) {
            return;
        }

        auto const data = ReadAutocastData(cvarName);
        auto const petGuid = GetActivePetGuid();
        if (petGuid == 0 || std::all_of(data.begin(), data.end(), [](int32_t value) { return value < 0; })) {
            return;
        }

        for (uint32_t slot = 0; slot < kPetBarSlots; ++slot) {
            if (data[slot] >= 0) {
                RestoreSlotAutocast(petGuid, slot, data[slot] != 0);
            }
        }
        if (data[kReactionKey] >= 0) {
            RestoreReaction(petGuid, static_cast<uint32_t>(data[kReactionKey]));
        }

        auto const signalEvent = reinterpret_cast<SignalEventT>(Offsets::SignalEvent);
        signalEvent(game::PET_BAR_UPDATE);

        DEBUG_LOG("Restored greater demon autocast for displayId=" << displayId << " petGuid=" << petGuid
            << " cvar=" << cvarName);
    }

    void __fastcall CGPetInfo_SetPetHook(void *thisptr, void *dummy_edx,
                              uint32_t guid1, uint32_t guid2) {
        auto const activePetGuid = GetActivePetGuid();

        auto const origSetPet = CGPetInfo_SetPetOriginal;
        origSetPet(thisptr, dummy_edx, guid1, guid2);

        auto const newPetGuid = GetActivePetGuid();
        if (activePetGuid != newPetGuid) {
            DEBUG_LOG("Active pet guid changed from " << activePetGuid << " to " << newPetGuid);

            if (gUserSettings.preserveGreaterDemonAutocast && newPetGuid != 0) {
                RestoreGreaterDemonAutocastPreferences();
            }
        }
    }

    void __fastcall TogglePetSlotAutocastHook(uint32_t slot) {
        TogglePetSlotAutocastOriginal(slot);

        // the slot's state after the toggle, which leaves it as it was when its gates refuse
        if (!gUserSettings.preserveGreaterDemonAutocast || slot >= kPetBarSlots) {
            return;
        }
        auto const word = PetBar()[slot];
        if ((word & kAutocastableBit) != 0) {
            SaveGreaterDemonPreference(slot, (word & kAutocastOnBit) != 0 ? 1 : 0);
        }
    }

    void __fastcall PressPetActionHook(uint32_t *action, uint64_t *target) {
        auto const isReaction = action && (game::UnitActionButtonType(*action) & 0x3F) == kReactionActionType;
        PressPetActionOriginal(action, target);

        // the reaction the press left, which is the old one when its gates refuse
        if (isReaction && gUserSettings.preserveGreaterDemonAutocast) {
            SaveGreaterDemonPreference(kReactionKey, *reinterpret_cast<uint32_t *>(Offsets::PetReactionMode) & 0xFF);
        }
    }

    const HookRegistration kHooks[] = {
        {Offsets::CGPetInfo_SetPet, &CGPetInfo_SetPetHook, &CGPetInfo_SetPetOriginal},
        {Offsets::TogglePetSlotAutocast, &TogglePetSlotAutocastHook, &TogglePetSlotAutocastOriginal},
        {Offsets::PressPetAction, &PressPetActionHook, &PressPetActionOriginal},
    };
}
