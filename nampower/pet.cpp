//
// Created by pmacc on 3/1/2026.
//

#include "main.hpp"

#include "game.hpp"
#include "helper.hpp"
#include "logging.hpp"
#include "offsets.hpp"
#include "registration.hpp"

#include <map>
#include <cstdlib>
#include <sstream>
#include <string>

namespace Nampower {
    using CGPetInfo_SetPetT = void (__fastcall *)(void *thisptr, void *dummy_edx, uint32_t guid1, uint32_t guid2);
    using TogglePetSlotAutocastT = void (__fastcall *)(uint32_t slot);
    // copies a pet bar slot word into the raw pet spell array, to the entry with the same spell
    using SyncPetSlotToSpellArrayT = void (__fastcall *)(uint32_t *slotWord);
    using PressPetActionT = void (__fastcall *)(uint32_t *action, uint64_t *target);
    // sets the reaction byte of the pet mode word and signals PET_BAR_UPDATE
    using SetPetReactionT = void (__fastcall *)(uint32_t reaction);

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

    uint32_t GetActivePetDisplayId() {
        auto const activePetGuid = *reinterpret_cast<uint64_t *>(Offsets::ActivePetGuid);
        if (activePetGuid == 0) {
            return 0;
        }

        auto *petUnit = game::GetObjectPtr(activePetGuid);
        if (!petUnit) {
            return 0;
        }

        auto *unitFields = game::GetUnitFields(petUnit);
        if (!unitFields) {
            return 0;
        }

        return unitFields->displayId;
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

    std::string SerializeAutocastData(const std::map<uint32_t, uint32_t> &autocastData) {
        std::ostringstream out;
        bool first = true;
        for (auto const &entry: autocastData) {
            if (!first) {
                out << ",";
            }
            out << entry.first << ":" << entry.second;
            first = false;
        }
        return out.str();
    }

    void ParseAutocastData(const std::string &serialized, std::map<uint32_t, uint32_t> &autocastData) {
        autocastData.clear();
        if (serialized.empty()) {
            return;
        }

        size_t start = 0;
        while (start < serialized.size()) {
            size_t end = serialized.find(',', start);
            if (end == std::string::npos) {
                end = serialized.size();
            }

            std::string token = serialized.substr(start, end - start);
            size_t colonPos = token.find(':');
            if (colonPos != std::string::npos && colonPos > 0 && colonPos + 1 < token.size()) {
                std::string slotStr = token.substr(0, colonPos);
                std::string actionStr = token.substr(colonPos + 1);

                char *slotEnd = nullptr;
                char *actionEnd = nullptr;
                unsigned long slotValue = std::strtoul(slotStr.c_str(), &slotEnd, 10);
                unsigned long actionValue = std::strtoul(actionStr.c_str(), &actionEnd, 10);

                if (slotEnd && *slotEnd == '\0' &&
                    actionEnd && *actionEnd == '\0' &&
                    slotValue <= 0xFFFFFFFFul &&
                    actionValue <= 0xFFFFFFFFul) {
                    autocastData[static_cast<uint32_t>(slotValue)] = static_cast<uint32_t>(actionValue);
                }
            }

            start = end + 1;
        }
    }

    // Saves value under key in the active greater demon's data: a bar slot's autocast state (1 on, 0 off) or
    // the reaction under kReactionKey
    void SaveGreaterDemonPreference(uint32_t key, uint32_t value) {
        const char *cvarName = GetAutocastCvarNameForDisplayId(GetActivePetDisplayId());
        if (!cvarName) {
            return;
        }

        const char *cvarDataPtr = GetStringCvar(cvarName);
        std::map<uint32_t, uint32_t> autocastData;
        ParseAutocastData(cvarDataPtr ? cvarDataPtr : "", autocastData);
        autocastData[key] = value;

        std::string serialized = SerializeAutocastData(autocastData);
        std::string lua = "SetCVar(\"";
        lua += cvarName;
        lua += "\",\"";
        lua += serialized;
        lua += "\")";
        LuaCall(lua.c_str());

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
        dataStore.Finalize();
        reinterpret_cast<ClientServices_SendT>(Offsets::ClientServices_Send)(&dataStore);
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
        dataStore.Finalize();
        reinterpret_cast<ClientServices_SendT>(Offsets::ClientServices_Send)(&dataStore);
    }

    void RestoreGreaterDemonAutocastPreferences() {
        uint32_t displayId = GetActivePetDisplayId();
        const char *cvarName = GetAutocastCvarNameForDisplayId(displayId);
        if (!cvarName) {
            return;
        }

        const char *cvarDataPtr = GetStringCvar(cvarName);
        std::map<uint32_t, uint32_t> autocastData;
        ParseAutocastData(cvarDataPtr ? cvarDataPtr : "", autocastData);
        if (autocastData.empty()) {
            return;
        }

        auto const petGuid = *reinterpret_cast<uint64_t *>(Offsets::ActivePetGuid);
        if (petGuid == 0) {
            return;
        }

        for (auto const &entry: autocastData) {
            if (entry.first < kPetBarSlots) {
                RestoreSlotAutocast(petGuid, entry.first, entry.second != 0);
            } else if (entry.first == kReactionKey) {
                RestoreReaction(petGuid, entry.second);
            }
        }

        auto const signalEvent = reinterpret_cast<SignalEventT>(Offsets::SignalEvent);
        signalEvent(game::PET_BAR_UPDATE);

        DEBUG_LOG("Restored greater demon autocast for displayId=" << displayId << " petGuid=" << petGuid
            << " cvar=" << cvarName);
    }

    void __fastcall CGPetInfo_SetPetHook(void *thisptr, void *dummy_edx,
                              uint32_t guid1, uint32_t guid2) {
        auto activePetGuid = *reinterpret_cast<uint64_t *>(Offsets::ActivePetGuid);

        auto const origSetPet = CGPetInfo_SetPetOriginal;
        origSetPet(thisptr, dummy_edx, guid1, guid2);

        uint64_t newPetGuid = *reinterpret_cast<uint64_t *>(Offsets::ActivePetGuid);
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
