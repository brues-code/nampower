//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "game.hpp"
#include "main.hpp"

namespace Nampower {
    // Puts a non GCD cast at the back of gNonGcdCastQueue, or with replaceMatchingNonGcdCategory in the place of a
    // queued one of the same GCD category
    void QueueNonGcd(const CastSpellParams &params);

    void CastQueuedNonGcdSpell();

    void CastQueuedNormalSpell();

    void ReplayCast(const CastSpellParams &params);

    void TriggerSpellQueuedEvent(QueueEvents queueEventCode, uint32_t spellId);
}
