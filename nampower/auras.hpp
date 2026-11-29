//
// Created by pmacc on 12/7/2025.
//

#pragma once

#include <Windows.h>
#include "main.hpp"

namespace Nampower {
    constexpr int MAX_AURA_SLOTS = 48;

    extern uint32_t gAuraExpirationTime[MAX_AURA_SLOTS];

    using CGUnit_C_OnAuraRemovedT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx,uint32_t slot, uint32_t spellId);
    using CGUnit_C_OnAuraAddedT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx,uint32_t slot, uint32_t spellId);
    using CGUnit_C_OnAuraStacksChangedT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx, int slot, uint8_t stackCount);
    using UnitCombatLogUnitDeadT = void (__fastcall *)(uint64_t guid);
    using CGBuffBar_UpdateDurationT = void (__fastcall *)(uint8_t auraSlot, int durationMs);

    bool IsAuraHiddenForLua(uint32_t spellId);

    extern CGUnit_C_OnAuraRemovedT CGUnit_C_OnAuraRemovedOriginal;
    void __fastcall CGUnit_C_OnAuraRemovedHook(uintptr_t *unit, void *dummy_edx, uint32_t slot, uint32_t spellId);

    extern CGUnit_C_OnAuraAddedT CGUnit_C_OnAuraAddedOriginal;
    void __fastcall CGUnit_C_OnAuraAddedHook(uintptr_t *unit, void *dummy_edx, uint32_t slot, uint32_t spellId);

    extern CGUnit_C_OnAuraStacksChangedT CGUnit_C_OnAuraStacksChangedOriginal;
    void __fastcall CGUnit_C_OnAuraStacksChangedHook(uintptr_t *unit, void *dummy_edx, int slot, uint8_t stackCount);

    extern UnitCombatLogUnitDeadT UnitCombatLogUnitDeadOriginal;
    void __fastcall UnitCombatLogUnitDeadHook(uint64_t guid);

    extern CGBuffBar_UpdateDurationT CGBuffBar_UpdateDurationOriginal;
    void __fastcall CGBuffBar_UpdateDurationHook(uint8_t auraSlot, int durationMs);
}
