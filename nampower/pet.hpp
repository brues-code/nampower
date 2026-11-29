//
// Created by pmacc on 3/1/2026.
//

#pragma once

#include "main.hpp"

namespace Nampower {
    using CGPetInfo_SetPetT = void (__fastcall *)(void *thisptr, void *dummy_edx, uint32_t guid1, uint32_t guid2);
    using TogglePetSlotAutocastT = void (__fastcall *)(uint32_t slot);
    using CGPetInfo_GetPetSpellActionT = void (__fastcall *)(uint32_t *action);
    using CGPetInfo_SendPetActionT = void (__fastcall *)(uint32_t *action, uint64_t *target);

    extern CGPetInfo_SetPetT CGPetInfo_SetPetOriginal;
    void __fastcall CGPetInfo_SetPetHook(void *thisptr, void *dummy_edx, uint32_t guid1, uint32_t guid2);

    extern TogglePetSlotAutocastT TogglePetSlotAutocastOriginal;
    void __fastcall TogglePetSlotAutocastHook(uint32_t slot);

    extern CGPetInfo_GetPetSpellActionT CGPetInfo_GetPetSpellActionOriginal;
    void __fastcall CGPetInfo_GetPetSpellActionHook(uint32_t *action);

    extern CGPetInfo_SendPetActionT CGPetInfo_SendPetActionOriginal;
    void __fastcall CGPetInfo_SendPetActionHook(uint32_t *action, uint64_t *target);

    void SaveGreaterDemonPreferences(uint32_t spellSlot, uint32_t actionData);
    void RestoreGreaterDemonAutocastPreferences();
}
