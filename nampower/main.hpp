//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include <windows.h>

#include <string>

#include "game.hpp"
#include "types.h"
#include "castqueue.h"
#include "cdatastore.hpp"
#include "clock.hpp"

namespace Nampower {
    constexpr uint32_t MAX_TIME_SINCE_LAST_CAST_FOR_QUEUE = 10000; // time limit in ms after which queued casts are ignored in errors
    constexpr uint32_t DYNAMIC_BUFFER_INCREMENT = 5; // amount to adjust buffer in ms on errors/lack of errors
    constexpr uint32_t BUFFER_INCREASE_FREQUENCY = 5000; // time in ms between changes to raise buffer
    constexpr uint32_t BUFFER_DECREASE_FREQUENCY = 10000; // time in ms between changes to lower buffer

    // Disenchant quality bitmasks
    constexpr uint32_t DISENCHANT_QUALITY_GREEN = 0x01;   // Uncommon
    constexpr uint32_t DISENCHANT_QUALITY_BLUE = 0x02;    // Rare
    constexpr uint32_t DISENCHANT_QUALITY_PURPLE = 0x04;  // Epic

    constexpr uint32_t DISENCHANT_SPELL_ID = 13262;
    constexpr uint32_t AUTO_SHOT_SPELL_ID = 75;

    // set by the build from NAMPOWER_TAG (nampower/CMakeLists.txt)
    constexpr uint32_t MAJOR_VERSION = NAMPOWER_VERSION_MAJOR;
    constexpr uint32_t MINOR_VERSION = NAMPOWER_VERSION_MINOR;
    constexpr uint32_t PATCH_VERSION = NAMPOWER_VERSION_PATCH;
    constexpr bool DEVELOPMENT_BUILD = NAMPOWER_DEVELOPMENT_BUILD;

    constexpr int32_t LUA_REGISTRYINDEX = -10000;

    extern uint32_t gLastBufferIncreaseTimeMs;
    extern uint32_t gLastBufferDecreaseTimeMs;

    extern uint32_t gBufferTimeMs;   // adjusts dynamically depending on errors

    extern uint32_t gDisenchantItemId;
    extern uint32_t gDisenchantQuality;
    extern bool gDisenchantIncludeSoulbound;
    extern uint32_t gNextDisenchantTimeMs;

    extern bool gForceQueueCast;
    extern bool gNoQueueCast;

    extern uint64_t gNextCastId;

    extern uint32_t gLastServerSpellDelayMs;

    /* Configurable settings set by user */
    extern UserSettings gUserSettings;

    extern LastCastData gLastCastData;
    extern CastData gCastData;

    extern CastSpellParams gLastNormalCastParams;
    extern CastSpellParams gLastOnSwingCastParams;
    // the non gcd spell queued to retry when its cooldown ends; kept out of gNonGcdCastQueue until then
    extern CastSpellParams gCooldownNonGcdCastParams;

    extern CastQueue gNonGcdCastQueue;
    extern CastQueue gCastHistory;

    using CGSpellBook_CastSpellT = void (__fastcall *)(uint32_t spellSlot, int bookType, uint64_t target);
    using Spell_C_CastSpellT = bool (__fastcall *)(uintptr_t *playerUnit, uint32_t spellId, game::CGItem_C *item,
                                           std::uint64_t targetGuid);
    using SignalEventT = void (__fastcall *)(game::Events);
    using PacketHandlerT = int (__stdcall *)(uint32_t *opCode, CDataStore *packet);
    using LuaScriptT = uint32_t (__fastcall *)(uintptr_t *luaState);
    using GetGUIDFromNameT = std::uint64_t (__fastcall *)(const char *);
    using CVarLookupT = game::CVar *(__fastcall *)(const char *);

    uint32_t GetLatencyMs();

    uint32_t GetServerDelayMs();

    bool InSpellQueueWindow(uint32_t remainingCastTime, uint32_t remainingGcd, bool spellIsTargeting);


    void ResetChannelingFlags();

    void ResetCastFlags();

    void ResetOnSwingFlags();

    void ClearQueuedSpells();

    void ResetDisenchantState();

    void processQueues();

    uint32_t EffectiveCastEndMs();

    void SetSelectionTarget(uint64_t target);

    const char *GetStringCvar(const char *cvar);

    // sets a CVar as Lua SetCVar does: through its callback, marking the config for saving
    void SetStringCvar(const char *cvar, const char *value);
}
