//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "game.hpp"
#include <Windows.h>
#include "main.hpp"

namespace Nampower {
    void CastQueuedNonGcdSpell();

    void CastQueuedNormalSpell();

    void CastQueuedSpells();

    void ReplayCast(const CastSpellParams &params);

    void TriggerSpellQueuedEvent(QueueEvents queueEventCode, uint32_t spellId);

    void TriggerQuickcast();

    // the duration from the spell's DurationIndex, or 0 when it has none
    uint32_t GetChannelBaseDuration(const game::SpellRec *spell);
}
