//
// Created by pmacc on 12/7/2025.
//

#pragma once

#include "main.hpp"

namespace Nampower {
    constexpr int MAX_AURA_SLOTS = 48;

    // the client's expiry per aura slot of the active player, set by each duration packet (s_auraExpiry)
    uint32_t *AuraExpiryTimes();

    using CGUnit_C_OnAuraRemovedT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx,uint32_t slot, uint32_t spellId);
    using CGUnit_C_OnAuraAddedT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx,uint32_t slot, uint32_t spellId);
    using CGUnit_C_OnAuraStacksChangedT = void (__fastcall *)(uintptr_t *unit, void *dummy_edx, int slot, uint8_t stackCount);
    using UnitCombatLogUnitDeadT = void (__fastcall *)(uint64_t guid);
    using CGBuffBar_UpdateDurationT = void (__fastcall *)(uint8_t auraSlot, int durationMs);
    using IsAuraDisplayableT = bool (__fastcall *)(const game::SpellRec *spellRec);

    bool IsAuraHiddenForLua(uint32_t spellId);
}
