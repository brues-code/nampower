//
// Created by pmacc on 9/25/2024.
//

#pragma once

#include <minwindef.h>
#include <cstdint>

struct UserSettings {
    bool queueCastTimeSpells = true;
    bool queueInstantSpells = true;
    bool queueOnSwingSpells = false;
    bool queueChannelingSpells = true;
    bool queueTargetingSpells = true;
    bool queueSpellsOnCooldown = true;

    bool interruptChannelsOutsideQueueWindow = false;
    bool retryServerRejectedSpells = true;
    bool quickcastTargetingSpells = false;
    bool replaceMatchingNonGcdCategory = false;
    bool optimizeBufferUsingPacketTimings = false;

    bool preventRightClickTargetChange = false;
    bool preventRightClickPvPAttack = false;

    bool doubleCastToEndChannelEarly = false;
    bool quickcastOnDoubleCast = false;

    bool spamProtectionEnabled = true;
    bool enableAuraCastEvents = false;
    bool preserveGreaterDemonAutocast = true;

    bool enableUnitEventsPet = true;
    bool enableUnitEventsParty = true;
    bool enableUnitEventsRaid = true;
    bool enableUnitEventsMouseover = true;
    bool enableUnitEventsGuid = true;
    bool enableUnitEventsGuidFiltering = false;

    bool enableAutoAttackEvents = false;
    bool enableSpellStartEvents = false;
    bool enableSpellGoEvents = false;
    bool enableSpellHealEvents = false;
    bool enableSpellEnergizeEvents = false;
    bool enableKeyPressEvents = false;

    bool preventMountingWhenBuffCapped = true;
    bool enableEnhancedTooltips = true;
    bool enableLocalSetRaidTarget = true;

    uint32_t spellQueueWindowMs = 500;
    uint32_t onSwingBufferCooldownMs = 500;
    uint32_t channelQueueWindowMs = 1500;
    uint32_t targetingQueueWindowMs = 500;
    uint32_t cooldownQueueWindowMs = 250;

    uint32_t minBufferTimeMs = 55;
    uint32_t maxBufferIncreaseMs = 30;
    uint32_t nonGcdBufferTimeMs = 100;

    int32_t channelLatencyReductionPercentage = 75;
    uint32_t chatBubbleDistance = 60;
};

enum CastType {
    NORMAL,
    NON_GCD,
    ON_SWING,
    CHANNEL,
    TARGETING,
    TARGETING_NON_GCD
};

enum QueueEvents {
    ON_SWING_QUEUED,
    ON_SWING_QUEUE_POPPED,
    NORMAL_QUEUED,
    NORMAL_QUEUE_POPPED,
    NON_GCD_QUEUED,
    NON_GCD_QUEUE_POPPED,
    QUEUE_EVENT_COUNT // Keep track of the number of events
};

enum CastResult {
    WAITING_FOR_CAST,
    WAITING_FOR_SERVER,
    SERVER_SUCCESS,
    SERVER_FAILURE
};

struct CastSpellParams {
    uint64_t castId;

    /* Original cast spell function arguments.
     * Caster and item are stored by guid: the client can free their objects (e.g. on a loading screen)
     * before a queued cast is replayed. */
    uint64_t casterGuid;
    uint32_t spellId;
    uint64_t itemGuid;
    uint32_t itemId;
    uint64_t guid;
    /* *********************** */

    /* Additional data */
    uint32_t gcdCategory; // comes from spell->StartRecoveryCategory
    uint32_t castTimeMs; // spell's cast time in ms
    uint32_t castStartTimeMs; // event time in ms
    CastType castType;
    uint32_t numRetries;
    CastResult castResult;
    bool precastVisualSkipped = false; // the client did not play the precast visual when sending this cast
};

struct LastCastData {
    uint32_t attemptTimeMs;  // last cast attempt time in ms
    uint32_t attemptSpellId; // last cast attempt spell id

    uint32_t castTimeMs;  // spell's cast time in ms

    uint32_t startTimeMs;  // event time in ms
    uint32_t channelStartTimeMs; // event time in ms
    uint32_t onSwingStartTimeMs; // event time in ms

    bool wasOnGcd;
};

struct CastData {
    uint32_t delayEndMs; // can't be reset by looking at CastingSpellId
    uint32_t castEndMs;
    uint32_t gcdEndMs;
    uint32_t attemptedCastTimeMs; // this ignoring on swing spells as they are independent

    uint32_t bufferMs;

    uint32_t castSpellId; // spell id for the active cast (when castEndMs is active)

    bool onSwingQueued;
    bool pendingOnSwingCast;
    uint32_t onSwingSpellId;

    uint32_t cooldownNormalEndMs;
    uint32_t cooldownNonGcdEndMs;
    bool cooldownNormalSpellQueued;
    bool cooldownNonGcdSpellQueued;

    bool normalSpellQueued;
    bool nonGcdSpellQueued;
    bool targetingSpellQueued;

    uint32_t targetingSpellId;

    bool castingQueuedSpell;
    uint32_t numRetries;

    bool cancellingSpell;
    bool ignoreCancelDueToCooldown;

    bool channeling;
    bool cancelChannelNextTick;
    uint32_t channelStartMs;
    uint32_t channelEndMs;
    uint32_t channelTickTimeMs;
    uint32_t channelNumTicks;
    uint32_t channelSpellId;
    uint32_t channelDuration;
};

struct EVENT_DATA_KEY {
    uint32_t key;
    uint32_t metaKeyState;
    uint32_t repeat;
    uint32_t time;
};

struct SpellSlotCacheEntry {
    int32_t slot;
    uint32_t type;
    uint32_t spellId; // the spell the slot held, so a hit is checked against the book as it is now
};
