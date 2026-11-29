/*
    Copyright (c) 2017-2023, namreeb (legal@namreeb.org)
    All rights reserved.

    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
    list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
    ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
    WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
    ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
    (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
    LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
    ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
    (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

    The views and conclusions contained in the software and documentation are those
    of the authors and should not be interpreted as representing official policies,
    either expressed or implied, of the FreeBSD Project.
*/

#include "logging.hpp"
#include "offsets.hpp"
#include "game.hpp"
#include "main.hpp"
#include "spellevents.hpp"
#include "spellcast.hpp"
#include "misc_scripts.hpp"
#include "chat.hpp"
#include "file_scripts.hpp"
#include "spell_scripts.hpp"
#include "player_scripts.hpp"
#include "unit_scripts.hpp"
#include "spellchannel.hpp"
#include "helper.hpp"
#include "items.hpp"
#include "item_scripts.hpp"
#include "cooldown_scripts.hpp"
#include "item_scripts.hpp"
#include "auras.hpp"
#include "lua_refs.hpp"
#include "autoattack.hpp"
#include "unit.hpp"
#include "pet.hpp"
#include "tooltip.hpp"
#include "quest.hpp"

#include <cstdint>
#include <memory>

#include <chrono>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cstdio>
#include <cstring>
#include <windows.h>
#include <MinHook.h>
#include <sys/stat.h>

namespace Nampower {
    SetCVarT Script_SetCVarOriginal = nullptr;
    OnSpriteRightClickT OnSpriteRightClickOriginal = nullptr;
    ISceneEndT ISceneEndOriginal = nullptr;
    InvalidFunctionPtrCheckT InvalidFunctionPtrCheckOriginal = nullptr;
    LoadScriptFunctionsT Player_LoadScriptFunctionsOriginal = nullptr;
    LoadScriptFunctionsT Glue_LoadScriptFunctionsOriginal = nullptr;
    FrameScript_CreateEventsT FrameScript_CreateEventsOriginal = nullptr;
    FrameScript_Object_RegisterScriptEventT FrameScript_Object_RegisterScriptEventOriginal = nullptr;
    FramescriptSetEventCountT Framescript_SetEventCountOriginal = nullptr;
    WowSysMessageOutputInitializeT SysMsgInitializeOriginal = nullptr;

    uint32_t gLastErrorTimeMs;
    uint32_t gLastBufferIncreaseTimeMs;
    uint32_t gLastBufferDecreaseTimeMs;

    uint32_t gBufferTimeMs; // adjusts dynamically depending on errors

    uint32_t gDisenchantItemId = 0;
    uint32_t gDisenchantQuality = 0; // 0 = unset
    bool gDisenchantIncludeSoulbound = false;
    uint32_t gNextDisenchantTimeMs = 0;

    bool gForceQueueCast;
    bool gNoQueueCast;
    bool gQueuesProcessed;

    bool lastCastUsedServerDelay;

    uint64_t gNextCastId = 1;

    uint32_t gRunningAverageLatencyMs;
    uint32_t gLastServerSpellDelayMs;

    UserSettings gUserSettings;

    LastCastData gLastCastData;
    CastData gCastData;

    CastSpellParams gLastNormalCastParams;
    CastSpellParams gLastOnSwingCastParams;

    CastQueue gNonGcdCastQueue = CastQueue(6);

    CastQueue gCastHistory = CastQueue(30);


    // Flags for one-time initialization
    std::once_flag initHooksFlag;

    // Forward declarations for hook functions
    void __stdcall Player_LoadScriptFunctionsHook();

    void __stdcall Glue_LoadScriptFunctionsHook();

    void __fastcall FrameScript_CreateEventsHook(int param_1, uint32_t maxEventId);

    uint32_t __fastcall FrameScript_Object_RegisterScriptEventHook(void *thisPtr,
                                                        void *dummy_edx, char *eventName);

    void __fastcall Framescript_SetEventCountHook(void *thisPtr, void *dummy_edx,
                                       uint32_t count);

    uint32_t GetTime() {
        return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::high_resolution_clock::now().time_since_epoch()).count()) - gStartTime;
    }

    std::string GetHumanReadableTime() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

        std::tm buf;
        localtime_s(&buf, &in_time_t);

        std::stringstream ss;
        ss << std::put_time(&buf, "%Y-%m-%d %X");
        ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        return ss.str();
    }

    uint64_t GetWowTimeMs() {
        auto const osGetAsyncTimeMs = reinterpret_cast<GetTimeMsT>(Offsets::OsGetAsyncTimeMs);
        return osGetAsyncTimeMs();
    }

    void LuaCall(const char *code) {
        auto function = (LuaCallT) Offsets::lua_call;
        function(code, "Unused");
    }
    uintptr_t *GetLuaStatePtr() {
        typedef uintptr_t *(__fastcall *GETCONTEXT)(void);
        static auto p_GetContext = reinterpret_cast<GETCONTEXT>(Offsets::lua_state_ptr);
        return p_GetContext();
    }

    void SetTarget(uint64_t target) {
        auto setTargetFn = reinterpret_cast<TargetUnitT>(Offsets::ScriptTargetUnit);
        setTargetFn(&target);
    }

    void SetSelectionTarget(uint64_t target) {
        auto dataStore = CDataStore();
        uint32_t opcode = 317; // CMSG_SET_SELECTION
        dataStore.Put(opcode);
        dataStore.Put(target);

        dataStore.Finalize();

        auto const clientServicesSend = reinterpret_cast<ClientServices_SendT>(Offsets::ClientServices_Send);
        clientServicesSend(&dataStore);
    }

    void SetAttackTarget(uint64_t target) {
        auto dataStore = CDataStore();
        uint32_t opcode = 0x141; // CMSG_ATTACKSWING
        dataStore.Put(opcode);
        dataStore.Put(target);

        dataStore.Finalize();

        auto const clientServicesSend = reinterpret_cast<ClientServices_SendT>(Offsets::ClientServices_Send);
        clientServicesSend(&dataStore);
    }

    void RegisterLuaFunction(char *name, uintptr_t *func) {
        DEBUG_LOG("Registering " << name << " to " << func);
        auto const registerFunction = reinterpret_cast<FrameScript_RegisterFunctionT>(
            Offsets::FrameScript_RegisterFunction);
        registerFunction(name, func);
    }

    // when the game first launches there won't be a cached latency value for 10-20 seconds and this will return 0
    uint32_t GetLatencyMs() {
        auto const getConnection = reinterpret_cast<GetClientConnectionT>(Offsets::GetClientConnection);
        auto const getNetStats = reinterpret_cast<GetNetStatsT>(Offsets::GetNetStats);

        auto connectionPtr = getConnection();

        float bytesIn, bytesOut;
        uint32_t latency;

        getNetStats(connectionPtr, &bytesIn, &bytesOut, &latency);

        // update running average
        if (latency > 0) {
            if (gRunningAverageLatencyMs == 0) {
                // first time
                gRunningAverageLatencyMs = latency;
                // ignore big spikes
            } else if (latency < gRunningAverageLatencyMs * 2) {
                gRunningAverageLatencyMs = (gRunningAverageLatencyMs * 9 + latency) / 10;
            }
        }

        return gRunningAverageLatencyMs;
    }

    uint32_t GetServerDelayMs() {
        // if we have a gLastServerSpellDelayMs that seems reasonable, use it
        // occasionally the server will take a long time to respond to a spell cast, in which case default to gBufferTimeMs
        // if gLastServerSpellDelayMs == 0, then we don't have a valid value for the last cast
        if (gUserSettings.optimizeBufferUsingPacketTimings && !lastCastUsedServerDelay) {
            if (gLastServerSpellDelayMs > 0 && gLastServerSpellDelayMs < 200) {
                lastCastUsedServerDelay = true;
                return gLastServerSpellDelayMs;
            }
        }

        lastCastUsedServerDelay = false;

        return gBufferTimeMs;
    }

    bool InSpellQueueWindow(uint32_t remainingCastTime, uint32_t remainingGcd, bool spellIsTargeting) {
        auto currentTime = GetTime();

        uint32_t queueWindow = 0;

        if (gCastData.channeling) {
            if (gUserSettings.queueChannelingSpells) {
                if (gCastData.cancelChannelNextTick) {
                    return true;
                }

                auto const remainingChannelTime = (gCastData.channelEndMs > currentTime)
                                                      ? gCastData.channelEndMs -
                                                        currentTime
                                                      : 0;
                return remainingChannelTime < gUserSettings.channelQueueWindowMs;
            }
        } else if (spellIsTargeting) {
            queueWindow = gUserSettings.targetingQueueWindowMs;
        } else {
            queueWindow = gUserSettings.spellQueueWindowMs;
        }

        if (remainingCastTime > 0) {
            return remainingCastTime < queueWindow || gForceQueueCast;
        }

        if (remainingGcd > 0) {
            return remainingGcd < queueWindow || gForceQueueCast;
        }

        return false;
    }

    bool IsNonSwingSpellQueued() {
        return gCastData.nonGcdSpellQueued || gCastData.normalSpellQueued;
    }

    uint32_t EffectiveCastEndMs() {
        if (gCastData.channeling && gUserSettings.queueChannelingSpells) {
            if (gUserSettings.interruptChannelsOutsideQueueWindow) {
                auto currentTime = GetTime();
                auto const remainingChannelTime = (gCastData.channelEndMs > currentTime)
                                                      ? gCastData.channelEndMs -
                                                        currentTime
                                                      : 0;
                if (remainingChannelTime < gUserSettings.channelQueueWindowMs) {
                    return gCastData.channelEndMs;
                }
            } else {
                return gCastData.channelEndMs;
            }
        }

        return max(gCastData.castEndMs, gCastData.delayEndMs);
    }

    void ResetChannelingFlags() {
        gCastData.cancelChannelNextTick = false;

        gCastData.channeling = false;
        gCastData.channelStartMs = 0;
        gCastData.channelEndMs = 0;
        gCastData.channelSpellId = 0;

        gCastData.channelTickTimeMs = 0;
        gCastData.channelNumTicks = 0;
    }

    void ResetCastFlags() {
        // don't reset delayEndMs
        gCastData.castEndMs = 0;
        gCastData.castSpellId = 0;
        gCastData.gcdEndMs = 0;
        ResetChannelingFlags();
    }

    void ResetOnSwingFlags() {
        gCastData.onSwingQueued = false;
        gCastData.onSwingSpellId = 0;
    }

    void ClearQueuedSpells() {
        if (gCastData.normalSpellQueued || gCastData.cooldownNormalSpellQueued) {
            TriggerSpellQueuedEvent(NORMAL_QUEUE_POPPED, gLastNormalCastParams.spellId);
            gCastData.normalSpellQueued = false;
            gCastData.cooldownNormalSpellQueued = false;
        }

        if (gCastData.nonGcdSpellQueued || gCastData.cooldownNonGcdSpellQueued) {
            while (!gNonGcdCastQueue.isEmpty()) {
                auto castParams = gNonGcdCastQueue.pop();
                TriggerSpellQueuedEvent(NON_GCD_QUEUE_POPPED, castParams.spellId);
            }
            gCastData.nonGcdSpellQueued = false;
            gCastData.cooldownNonGcdSpellQueued = false;
        }
        gCastData.targetingSpellQueued = false;
        gCastData.targetingSpellId = 0;
    }

    void ResetDisenchantState() {
        gDisenchantItemId = 0;
        gDisenchantQuality = 0;
        gDisenchantIncludeSoulbound = false;
        gNextDisenchantTimeMs = 0;
    }

    void checkForStopChanneling() {
        if (gUserSettings.queueChannelingSpells && IsNonSwingSpellQueued()) {
            // for channels just end channeling
            auto const currentTime = GetTime();
            auto const elapsed = currentTime - gLastCastData.channelStartTimeMs;

            auto remainingChannelTime = (gCastData.channelEndMs > currentTime)
                                            ? gCastData.channelEndMs - currentTime
                                            : 0;

            auto const currentLatency = GetLatencyMs();
            uint32_t latencyReduction = 0;
            if (currentLatency > 0 && gUserSettings.channelLatencyReductionPercentage != 0) {
                latencyReduction = ((uint32_t) currentLatency * gUserSettings.channelLatencyReductionPercentage) / 100;

                if (remainingChannelTime > latencyReduction) {
                    remainingChannelTime -= latencyReduction;
                } else {
                    remainingChannelTime = 0;
                }
            }


            if (remainingChannelTime <= 0) {
                DEBUG_LOG("Ending channel [" << elapsed << " elapsed > "
                    << gCastData.channelDuration << " original duration "
                    << " latency reduction " << latencyReduction << "]"
                    << " triggering queued spells");

                ResetChannelingFlags();
            } else if (gCastData.cancelChannelNextTick &&
                       gCastData.channelStartMs > 0 &&
                       currentTime - gCastData.channelStartMs < 60000) {
                auto nextTickTimeMs = gCastData.channelStartMs;

                // find the next tick time but don't choose the next tick until gBufferTimeMs has passed after a tick
                while (nextTickTimeMs < currentTime - gBufferTimeMs) {
                    nextTickTimeMs += gCastData.channelTickTimeMs;
                }

                uint32_t remainingTickTime = 0;
                if (nextTickTimeMs > currentTime) {
                    remainingTickTime = nextTickTimeMs - currentTime;
                }

                if (remainingTickTime > 0) {
                    if (currentLatency > 0 && gUserSettings.channelLatencyReductionPercentage != 0) {
                        if (remainingTickTime > latencyReduction) {
                            remainingTickTime -= latencyReduction;
                        } else {
                            remainingTickTime = 0;
                        }
                    } else {
                        // default to reducing by gBufferTimeMs
                        if (remainingTickTime > gBufferTimeMs) {
                            remainingTickTime -= gBufferTimeMs;
                        } else {
                            remainingTickTime = 0;
                        }
                    }
                }

                if (remainingTickTime <= 0) {
                    DEBUG_LOG("Ending channel due to cancelChannelNextTick. "
                        << "Remaining tick time: " << nextTickTimeMs - currentTime
                        << " latency reduction: " << latencyReduction);
                    ResetChannelingFlags();
                }
            }
        }
    }

    bool processQueues() {
        if (!gCastData.channeling && !gQueuesProcessed) {
            gQueuesProcessed = true;

            // check for high priority script
            if (RunQueuedScript(1)) {
                // script ran, stop processing
                return true;
            }

            // check for non gcd spell
            if (gCastData.nonGcdSpellQueued) {
                auto currentTime = GetTime();

                if (EffectiveCastEndMs() <= currentTime) {
                    CastQueuedNonGcdSpell();
                    return true;
                }
            }

            // check for cooldown non gcd spell
            if (gCastData.cooldownNonGcdSpellQueued) {
                auto currentTime = GetTime();

                if (gCastData.cooldownNonGcdEndMs <= currentTime) {
                    DEBUG_LOG("Non gcd spell cooldown up, casting queued spell");
                    // trigger the regular non gcd queuing and turn off cooldownNonGcdSpellQueued
                    gCastData.cooldownNonGcdSpellQueued = false;
                    gCastData.nonGcdSpellQueued = true;
                    CastQueuedNonGcdSpell();
                    return true;
                }
            }

            // check for medium priority script
            if (RunQueuedScript(2)) {
                // script ran, stop processing
                return true;
            }

            // check for normal spell
            if (gCastData.normalSpellQueued) {
                auto currentTime = GetTime();

                auto effectiveCastEndMs = EffectiveCastEndMs();
                // get max of cooldown and gcd
                auto delay = effectiveCastEndMs > gCastData.gcdEndMs ? effectiveCastEndMs : gCastData.gcdEndMs;

                if (delay <= currentTime) {
                    // if more than MAX_TIME_SINCE_LAST_CAST_FOR_QUEUE seconds have passed since the last cast, ignore
                    if (currentTime - gLastCastData.startTimeMs < MAX_TIME_SINCE_LAST_CAST_FOR_QUEUE) {
                        CastQueuedNormalSpell();
                        return true;
                    } else {
                        DEBUG_LOG("Ignoring queued cast of " << game::GetSpellName(gLastNormalCastParams.spellId)
                            << " due to max time since last cast");
                        TriggerSpellQueuedEvent(NORMAL_QUEUE_POPPED, gLastNormalCastParams.spellId);
                        gCastData.normalSpellQueued = false;
                        gCastData.targetingSpellQueued = false;
                        gCastData.targetingSpellId = 0;
                    }
                }
            }

            // check for cooldown normal spell
            if (gCastData.cooldownNormalSpellQueued) {
                auto currentTime = GetTime();

                if (gCastData.cooldownNormalEndMs <= currentTime) {
                    DEBUG_LOG("Spell cooldown up, casting queued spell");
                    // trigger the regular non gcd queuing and turn off cooldownNonGcdSpellQueued
                    gCastData.cooldownNormalSpellQueued = false;
                    gCastData.normalSpellQueued = true;
                    CastQueuedNormalSpell();
                    return true;
                }
            }

            if (RunQueuedScript(3)) {
                // script ran, stop processing
                return true;
            }

            // Check for disenchant all
            if (gDisenchantItemId != 0 || gDisenchantQuality != 0) {
                auto currentTime = GetTime();

                // Try to disenchant when timer has elapsed
                if (gNextDisenchantTimeMs <= currentTime) {
                    if (TryDisenchant()) {
                        return true;
                    }
                }
            }
        }

        gQueuesProcessed = true;

        // Process item export if active (low priority, runs when nothing else is queued)
        // ProcessItemExport();

        return false;
    }

    int __fastcall OnSpriteRightClickHook(uint64_t objectGUID) {
        auto const onSpriteRightClick = OnSpriteRightClickOriginal;

        auto const currentTargetGuid = game::GetCurrentTargetGuid();

        // if we have a target that is not the right click target, ignore the right click
        if (gUserSettings.preventRightClickTargetChange && currentTargetGuid &&
            currentTargetGuid != objectGUID) {
            auto unitOrPlayer = game::ClntObjMgrObjectPtr(
                static_cast<game::TypeMask>(game::TYPEMASK_PLAYER | game::TYPEMASK_UNIT), objectGUID);

            // only prevent right click if guid is a unit/player
            if (unitOrPlayer) {
                auto GetUnitFromName = reinterpret_cast<GetUnitFromNameT>(Offsets::GetUnitFromName);
                auto const unit = GetUnitFromName("player");

                // combat check from Script_UnitAffectingCombat
                // only prevent right click if in combat
                if (unit && game::UnitIsInCombat(unit)) {
                    return 1;
                }
            }
        }

        if (gUserSettings.preventRightClickPvPAttack) {
            // check if clicking player
            auto playerUnit = game::ClntObjMgrObjectPtr(game::TYPEMASK_PLAYER, objectGUID);

            if (playerUnit && game::UnitIsPvpFlagged(playerUnit)) {
                // check if they have pvp enabled
                return 1;
            }
        }

        return onSpriteRightClick(objectGUID);
    }

    int *__fastcall ISceneEndHook(uintptr_t *ptr) {
        auto const iSceneEnd = ISceneEndOriginal;

        // check if it's time to end channeling
        if (gCastData.channeling) {
            checkForStopChanneling();
        }

        // process any queued spells/scripts
        processQueues();

        gQueuesProcessed = false;

        return iSceneEnd(ptr);
    }

    void __fastcall InvalidFunctionPtrCheckHook(uint32_t param_1) {
        // remove original call to allow registering lua functions at any address range
    }

    void updateFromCvar(const char *cvar, const char *value) {
        if (strcmp(cvar, "NP_QueueCastTimeSpells") == 0) {
            gUserSettings.queueCastTimeSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_QueueCastTimeSpells to " << gUserSettings.queueCastTimeSpells);
        } else if (strcmp(cvar, "NP_QueueInstantSpells") == 0) {
            gUserSettings.queueInstantSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_QueueInstantSpells to " << gUserSettings.queueInstantSpells);
        } else if (strcmp(cvar, "NP_QueueOnSwingSpells") == 0) {
            gUserSettings.queueOnSwingSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_QueueOnSwingSpells to " << gUserSettings.queueOnSwingSpells);
        } else if (strcmp(cvar, "NP_QueueChannelingSpells") == 0) {
            gUserSettings.queueChannelingSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_QueueChannelingSpells to " << gUserSettings.queueChannelingSpells);
        } else if (strcmp(cvar, "NP_QueueTargetingSpells") == 0) {
            gUserSettings.queueTargetingSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_QueueTargetingSpells to " << gUserSettings.queueTargetingSpells);
        } else if (strcmp(cvar, "NP_QueueSpellsOnCooldown") == 0) {
            gUserSettings.queueSpellsOnCooldown = atoi(value) != 0;
            DEBUG_LOG("Set NP_QueueSpellsOnCooldown to " << gUserSettings.queueSpellsOnCooldown);
        } else if (strcmp(cvar, "NP_InterruptChannelsOutsideQueueWindow") == 0) {
            gUserSettings.interruptChannelsOutsideQueueWindow = atoi(value) != 0;
            DEBUG_LOG("Set NP_InterruptChannelsOutsideQueueWindow to "
                << gUserSettings.interruptChannelsOutsideQueueWindow);
        } else if ((strcmp(cvar, "NP_RetryServerRejectedSpells") == 0)) {
            gUserSettings.retryServerRejectedSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_RetryServerRejectedSpells to " << gUserSettings.retryServerRejectedSpells);
        } else if (strcmp(cvar, "NP_QuickcastTargetingSpells") == 0) {
            gUserSettings.quickcastTargetingSpells = atoi(value) != 0;
            DEBUG_LOG("Set NP_QuickcastTargetingSpells to " << gUserSettings.quickcastTargetingSpells);
        } else if (strcmp(cvar, "NP_ReplaceMatchingNonGcdCategory") == 0) {
            gUserSettings.replaceMatchingNonGcdCategory = atoi(value) != 0;
            DEBUG_LOG("Set NP_ReplaceMatchingNonGcdCategory to " << gUserSettings.replaceMatchingNonGcdCategory);
        } else if (strcmp(cvar, "NP_OptimizeBufferUsingPacketTimings") == 0) {
            gUserSettings.optimizeBufferUsingPacketTimings = atoi(value) != 0;
            DEBUG_LOG("Set NP_OptimizeBufferUsingPacketTimings to " << gUserSettings.optimizeBufferUsingPacketTimings);
        } else if (strcmp(cvar, "NP_PreventRightClickTargetChange") == 0) {
            gUserSettings.preventRightClickTargetChange = atoi(value) != 0;
            DEBUG_LOG("Set NP_PreventRightClickTargetChange to " << gUserSettings.preventRightClickTargetChange);
        } else if (strcmp(cvar, "NP_PreventRightClickPvPAttack") == 0) {
            gUserSettings.preventRightClickPvPAttack = atoi(value) != 0;
            DEBUG_LOG("Set NP_PreventRightClickPvPAttack to " << gUserSettings.preventRightClickPvPAttack);
        } else if (strcmp(cvar, "NP_DoubleCastToEndChannelEarly") == 0) {
            gUserSettings.doubleCastToEndChannelEarly = atoi(value) != 0;
            DEBUG_LOG("Set NP_DoubleCastToEndChannelEarly to " << gUserSettings.doubleCastToEndChannelEarly);
        } else if (strcmp(cvar, "NP_QuickcastOnDoubleCast") == 0) {
            gUserSettings.quickcastOnDoubleCast = atoi(value) != 0;
            DEBUG_LOG("Set NP_QuickcastOnDoubleCast to " << gUserSettings.quickcastOnDoubleCast);
        } else if (strcmp(cvar, "NP_SpamProtectionEnabled") == 0) {
            gUserSettings.spamProtectionEnabled = atoi(value) != 0;
            DEBUG_LOG("Set NP_SpamProtectionEnabled to " << gUserSettings.spamProtectionEnabled);
        } else if (strcmp(cvar, "NP_PreserveGreaterDemonAutocast") == 0) {
            gUserSettings.preserveGreaterDemonAutocast = atoi(value) != 0;
            DEBUG_LOG("Set NP_PreserveGreaterDemonAutocast to " << gUserSettings.preserveGreaterDemonAutocast);
        } else if (strcmp(cvar, "NP_EnableUnitEventsPet") == 0) {
            gUserSettings.enableUnitEventsPet = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableUnitEventsPet to " << gUserSettings.enableUnitEventsPet);
        } else if (strcmp(cvar, "NP_EnableUnitEventsParty") == 0) {
            gUserSettings.enableUnitEventsParty = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableUnitEventsParty to " << gUserSettings.enableUnitEventsParty);
        } else if (strcmp(cvar, "NP_EnableUnitEventsRaid") == 0) {
            gUserSettings.enableUnitEventsRaid = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableUnitEventsRaid to " << gUserSettings.enableUnitEventsRaid);
        } else if (strcmp(cvar, "NP_EnableUnitEventsMouseover") == 0) {
            gUserSettings.enableUnitEventsMouseover = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableUnitEventsMouseover to " << gUserSettings.enableUnitEventsMouseover);
        } else if (strcmp(cvar, "NP_EnableUnitEventsGuid") == 0) {
            gUserSettings.enableUnitEventsGuid = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableUnitEventsGuid to " << gUserSettings.enableUnitEventsGuid);
        } else if (strcmp(cvar, "NP_EnableUnitEventsGuidFiltering") == 0) {
            gUserSettings.enableUnitEventsGuidFiltering = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableUnitEventsGuidFiltering to " << gUserSettings.enableUnitEventsGuidFiltering);
        } else if (strcmp(cvar, "NP_EnableAuraCastEvents") == 0) {
            gUserSettings.enableAuraCastEvents = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableAuraCastEvents to " << gUserSettings.enableAuraCastEvents);
        } else if (strcmp(cvar, "NP_EnableAutoAttackEvents") == 0) {
            gUserSettings.enableAutoAttackEvents = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableAutoAttackEvents to " << gUserSettings.enableAutoAttackEvents);
        } else if (strcmp(cvar, "NP_EnableSpellStartEvents") == 0) {
            gUserSettings.enableSpellStartEvents = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableSpellStartEvents to " << gUserSettings.enableSpellStartEvents);
        } else if (strcmp(cvar, "NP_EnableSpellGoEvents") == 0) {
            gUserSettings.enableSpellGoEvents = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableSpellGoEvents to " << gUserSettings.enableSpellGoEvents);
        } else if (strcmp(cvar, "NP_EnableSpellHealEvents") == 0) {
            gUserSettings.enableSpellHealEvents = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableSpellHealEvents to " << gUserSettings.enableSpellHealEvents);
        } else if (strcmp(cvar, "NP_EnableSpellEnergizeEvents") == 0) {
            gUserSettings.enableSpellEnergizeEvents = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableSpellEnergizeEvents to " << gUserSettings.enableSpellEnergizeEvents);
        } else if (strcmp(cvar, "NP_PreventMountingWhenBuffCapped") == 0) {
            gUserSettings.preventMountingWhenBuffCapped = atoi(value) != 0;
            DEBUG_LOG("Set NP_PreventMountingWhenBuffCapped to " << gUserSettings.preventMountingWhenBuffCapped);
        } else if (strcmp(cvar, "NP_EnableEnhancedTooltips") == 0) {
            gUserSettings.enableEnhancedTooltips = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableEnhancedTooltips to " << gUserSettings.enableEnhancedTooltips);
        } else if (strcmp(cvar, "NP_EnableLocalSetRaidTarget") == 0) {
            gUserSettings.enableLocalSetRaidTarget = atoi(value) != 0;
            DEBUG_LOG("Set NP_EnableLocalSetRaidTarget to " << gUserSettings.enableLocalSetRaidTarget);
        } else if (strcmp(cvar, "NP_MinBufferTimeMs") == 0) {
            gUserSettings.minBufferTimeMs = atoi(value);
            DEBUG_LOG("Set NP_MinBufferTimeMs and current buffer to " << gUserSettings.minBufferTimeMs);
            gBufferTimeMs = gUserSettings.minBufferTimeMs;
        } else if (strcmp(cvar, "NP_NonGcdBufferTimeMs") == 0) {
            gUserSettings.nonGcdBufferTimeMs = atoi(value);
            DEBUG_LOG("Set NP_NonGcdBufferTimeMs to " << gUserSettings.nonGcdBufferTimeMs);
        } else if (strcmp(cvar, "NP_MaxBufferIncreaseMs") == 0) {
            gUserSettings.maxBufferIncreaseMs = atoi(value);
            DEBUG_LOG("Set NP_MaxBufferIncreaseMs to " << gUserSettings.maxBufferIncreaseMs);
        } else if (strcmp(cvar, "NP_SpellQueueWindowMs") == 0) {
            gUserSettings.spellQueueWindowMs = atoi(value);
            DEBUG_LOG("Set NP_SpellQueueWindowMs to " << gUserSettings.spellQueueWindowMs);
        } else if (strcmp(cvar, "NP_OnSwingBufferCooldownMs") == 0) {
            gUserSettings.onSwingBufferCooldownMs = atoi(value);
            DEBUG_LOG("Set NP_OnSwingBufferCooldownMs to " << gUserSettings.onSwingBufferCooldownMs);
        } else if (strcmp(cvar, "NP_ChannelQueueWindowMs") == 0) {
            gUserSettings.channelQueueWindowMs = atoi(value);
            DEBUG_LOG("Set NP_ChannelQueueWindowMs to " << gUserSettings.channelQueueWindowMs);
        } else if (strcmp(cvar, "NP_TargetingQueueWindowMs") == 0) {
            gUserSettings.targetingQueueWindowMs = atoi(value);
            DEBUG_LOG("Set NP_TargetingQueueWindowMs to " << gUserSettings.targetingQueueWindowMs);
        } else if (strcmp(cvar, "NP_CooldownQueueWindowMs") == 0) {
            gUserSettings.cooldownQueueWindowMs = atoi(value);
            DEBUG_LOG("Set NP_CooldownQueueWindowMs to " << gUserSettings.cooldownQueueWindowMs);
        } else if (strcmp(cvar, "NP_ChannelLatencyReductionPercentage") == 0) {
            gUserSettings.channelLatencyReductionPercentage = atoi(value);
            DEBUG_LOG(
                "Set NP_ChannelLatencyReductionPercentage to " << gUserSettings.channelLatencyReductionPercentage);
        } else if (strcmp(cvar, "NP_NameplateDistance") == 0) {
            auto distance = std::stof(value);
            SetNameplateDistance(distance);
            DEBUG_LOG(
                "Set NP_NameplateDistance to " << distance);
        } else if (strcmp(cvar, "NP_ChatBubbleDistance") == 0) {
            gUserSettings.chatBubbleDistance = static_cast<uint32_t>(atoi(value));
            SetChatBubbleDistance(static_cast<float>(gUserSettings.chatBubbleDistance));
            DEBUG_LOG("Set NP_ChatBubbleDistance to " << gUserSettings.chatBubbleDistance);
        }
    }

    int __fastcall Script_SetCVarHook(uintptr_t *luaState) {
        auto const cvarSetOrig = Script_SetCVarOriginal;

        auto const lua_isstring = reinterpret_cast<lua_isstringT>(Offsets::lua_isstring);
        if (lua_isstring(luaState, 1)) {
            auto const lua_tostring = reinterpret_cast<lua_tostringT>(Offsets::lua_tostring);
            auto const cVarName = lua_tostring(luaState, 1);
            auto const cVarValue = lua_tostring(luaState, 2);
            // if cvar starts with "NP_", then we need to handle it
            if (strncmp(cVarName, "NP_", 3) == 0) {
                updateFromCvar(cVarName, cVarValue);
            }
        } // original function handles errors

        return cvarSetOrig(luaState);
    }

    int *GetIntCVar(const char *cvar) {
        auto const cvarLookup = reinterpret_cast<CVarLookupT>(Offsets::CVarLookup);
        auto *cvarPtr = cvarLookup(cvar);

        if (cvarPtr) {
            return &cvarPtr->m_intValue;
        }
        return nullptr;
    }

    const char *GetStringCvar(const char *cvar) {
        auto const cvarLookup = reinterpret_cast<CVarLookupT>(Offsets::CVarLookup);
        auto *cvarPtr = cvarLookup(cvar);
        if (!cvarPtr) {
            return nullptr;
        }

        return cvarPtr->m_stringValue;
    }

    void loadUserVar(const char *cvar) {
        int *value = GetIntCVar(cvar);
        if (value) {
            updateFromCvar(cvar, std::to_string(*value).c_str());
        } else {
            DEBUG_LOG("Using default value for " << cvar);
        }
    }

    bool isFileInUse(const char *filename) {
        HANDLE file = CreateFileA(filename, GENERIC_READ | GENERIC_WRITE,
                                  0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            DWORD error = GetLastError();
            if (error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION) {
                return true;
            }
            return false;
        }
        CloseHandle(file);
        return false;
    }

    bool safeRemove(const char *filename) {
        // If file doesn't exist, consider it successfully removed
        if (GetFileAttributesA(filename) == INVALID_FILE_ATTRIBUTES) {
            return true;
        }

        // Clear read-only attribute if set
        SetFileAttributesA(filename, FILE_ATTRIBUTE_NORMAL);

        // Try to delete with retries
        for (int i = 0; i < 3; i++) {
            if (DeleteFileA(filename)) {
                return true;
            }
            Sleep(10);
        }

        return false;
    }

    bool safeRename(const char *oldname, const char *newname) {
        if (isFileInUse(oldname) || isFileInUse(newname)) {
            return false;
        }
        return rename(oldname, newname) == 0;
    }

    void loadConfig() {
        gStartTime = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch()).count());

        // create logs directory if it doesn't exist
        CreateDirectoryA("Logs", NULL);

        // move any existing logs from root directory to Logs folder
        if (GetFileAttributesA("nampower_debug.log") != INVALID_FILE_ATTRIBUTES)
            safeRename("nampower_debug.log", "Logs\\nampower_debug.log");
        if (GetFileAttributesA("nampower_debug.log.1") != INVALID_FILE_ATTRIBUTES)
            safeRename("nampower_debug.log.1", "Logs\\nampower_debug.log.1");
        if (GetFileAttributesA("nampower_debug.log.2") != INVALID_FILE_ATTRIBUTES)
            safeRename("nampower_debug.log.2", "Logs\\nampower_debug.log.2");
        if (GetFileAttributesA("nampower_debug.log.3") != INVALID_FILE_ATTRIBUTES)
            safeRename("nampower_debug.log.3", "Logs\\nampower_debug.log.3");

        // remove/rename previous logs
        safeRemove("Logs\\nampower_debug.log.3");
        safeRename("Logs\\nampower_debug.log.2", "Logs\\nampower_debug.log.3");
        safeRename("Logs\\nampower_debug.log.1", "Logs\\nampower_debug.log.2");
        safeRename("Logs\\nampower_debug.log", "Logs\\nampower_debug.log.1");


        // open new log file
        debugLogFile.open("Logs\\nampower_debug.log");

        DEBUG_LOG("Loading nampower v" << MAJOR_VERSION << "." << MINOR_VERSION << "." << PATCH_VERSION);

        char defaultTrue[] = "1";
        char defaultFalse[] = "0";

        DEBUG_LOG("Registering/Loading CVars");

        // register cvars
        auto const CVarRegister = reinterpret_cast<CVarRegisterT>(Offsets::RegisterCVar);

        char NP_QueueCastTimeSpells[] = "NP_QueueCastTimeSpells";
        CVarRegister(NP_QueueCastTimeSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.queueCastTimeSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     5, // category
                     0, // unk2
                     0); // unk3

        char NP_QueueInstantSpells[] = "NP_QueueInstantSpells";
        CVarRegister(NP_QueueInstantSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.queueInstantSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_QueueChannelingSpells[] = "NP_QueueChannelingSpells";
        CVarRegister(NP_QueueChannelingSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.queueChannelingSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_QueueTargetingSpells[] = "NP_QueueTargetingSpells";
        CVarRegister(NP_QueueTargetingSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.queueTargetingSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_QueueOnSwingSpells[] = "NP_QueueOnSwingSpells";
        CVarRegister(NP_QueueOnSwingSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.queueOnSwingSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_QueueSpellsOnCooldown[] = "NP_QueueSpellsOnCooldown";
        CVarRegister(NP_QueueSpellsOnCooldown, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.queueSpellsOnCooldown ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_InterruptChannelsOutsideQueueWindow[] = "NP_InterruptChannelsOutsideQueueWindow";
        CVarRegister(NP_InterruptChannelsOutsideQueueWindow, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.interruptChannelsOutsideQueueWindow
                         ? defaultTrue
                         : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_RetryServerRejectedSpells[] = "NP_RetryServerRejectedSpells";
        CVarRegister(NP_RetryServerRejectedSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.retryServerRejectedSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_QuickcastTargetingSpells[] = "NP_QuickcastTargetingSpells";
        CVarRegister(NP_QuickcastTargetingSpells, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.quickcastTargetingSpells ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_MinBufferTimeMs[] = "NP_MinBufferTimeMs";
        CVarRegister(NP_MinBufferTimeMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.minBufferTimeMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_NonGcdBufferTimeMs[] = "NP_NonGcdBufferTimeMs";
        CVarRegister(NP_NonGcdBufferTimeMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.nonGcdBufferTimeMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_MaxBufferIncreaseMs[] = "NP_MaxBufferIncreaseMs";
        CVarRegister(NP_MaxBufferIncreaseMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.maxBufferIncreaseMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_SpellQueueWindowMs[] = "NP_SpellQueueWindowMs";
        CVarRegister(NP_SpellQueueWindowMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.spellQueueWindowMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ChannelQueueWindowMs[] = "NP_ChannelQueueWindowMs";
        CVarRegister(NP_ChannelQueueWindowMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.channelQueueWindowMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_TargetingQueueWindowMs[] = "NP_TargetingQueueWindowMs";
        CVarRegister(NP_TargetingQueueWindowMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.targetingQueueWindowMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_CooldownQueueWindowMs[] = "NP_CooldownQueueWindowMs";
        CVarRegister(NP_CooldownQueueWindowMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.cooldownQueueWindowMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableUnitEventsPet[] = "NP_EnableUnitEventsPet";
        CVarRegister(NP_EnableUnitEventsPet, nullptr, 0,
                     gUserSettings.enableUnitEventsPet ? defaultTrue : defaultFalse, nullptr, 1, 0, 0);

        char NP_EnableUnitEventsParty[] = "NP_EnableUnitEventsParty";
        CVarRegister(NP_EnableUnitEventsParty, nullptr, 0,
                     gUserSettings.enableUnitEventsParty ? defaultTrue : defaultFalse, nullptr, 1, 0, 0);

        char NP_EnableUnitEventsRaid[] = "NP_EnableUnitEventsRaid";
        CVarRegister(NP_EnableUnitEventsRaid, nullptr, 0,
                     gUserSettings.enableUnitEventsRaid ? defaultTrue : defaultFalse, nullptr, 1, 0, 0);

        char NP_EnableUnitEventsMouseover[] = "NP_EnableUnitEventsMouseover";
        CVarRegister(NP_EnableUnitEventsMouseover, nullptr, 0,
                     gUserSettings.enableUnitEventsMouseover ? defaultTrue : defaultFalse, nullptr, 1, 0, 0);

        char NP_EnableUnitEventsGuid[] = "NP_EnableUnitEventsGuid";
        CVarRegister(NP_EnableUnitEventsGuid, nullptr, 0,
                     gUserSettings.enableUnitEventsGuid ? defaultTrue : defaultFalse, nullptr, 1, 0, 0);

        char NP_EnableUnitEventsGuidFiltering[] = "NP_EnableUnitEventsGuidFiltering";
        CVarRegister(NP_EnableUnitEventsGuidFiltering, nullptr, 0,
                     gUserSettings.enableUnitEventsGuidFiltering ? defaultTrue : defaultFalse, nullptr, 1, 0, 0);

        char NP_EnableAuraCastEvents[] = "NP_EnableAuraCastEvents";
        CVarRegister(NP_EnableAuraCastEvents, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableAuraCastEvents ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableAutoAttackEvents[] = "NP_EnableAutoAttackEvents";
        CVarRegister(NP_EnableAutoAttackEvents, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableAutoAttackEvents ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableSpellStartEvents[] = "NP_EnableSpellStartEvents";
        CVarRegister(NP_EnableSpellStartEvents, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableSpellStartEvents ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableSpellGoEvents[] = "NP_EnableSpellGoEvents";
        CVarRegister(NP_EnableSpellGoEvents, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableSpellGoEvents ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableSpellHealEvents[] = "NP_EnableSpellHealEvents";
        CVarRegister(NP_EnableSpellHealEvents, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableSpellHealEvents ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableSpellEnergizeEvents[] = "NP_EnableSpellEnergizeEvents";
        CVarRegister(NP_EnableSpellEnergizeEvents, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableSpellEnergizeEvents ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_PreventMountingWhenBuffCapped[] = "NP_PreventMountingWhenBuffCapped";
        CVarRegister(NP_PreventMountingWhenBuffCapped, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.preventMountingWhenBuffCapped ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableEnhancedTooltips[] = "NP_EnableEnhancedTooltips";
        CVarRegister(NP_EnableEnhancedTooltips, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableEnhancedTooltips ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_OnSwingBufferCooldownMs[] = "NP_OnSwingBufferCooldownMs";
        CVarRegister(NP_OnSwingBufferCooldownMs, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.onSwingBufferCooldownMs).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ReplaceMatchingNonGcdCategory[] = "NP_ReplaceMatchingNonGcdCategory";
        CVarRegister(NP_ReplaceMatchingNonGcdCategory, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.replaceMatchingNonGcdCategory ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_OptimizeBufferUsingPacketTimings[] = "NP_OptimizeBufferUsingPacketTimings";
        CVarRegister(NP_OptimizeBufferUsingPacketTimings, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.optimizeBufferUsingPacketTimings
                         ? defaultTrue
                         : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_PreventRightClickTargetChange[] = "NP_PreventRightClickTargetChange";
        CVarRegister(NP_PreventRightClickTargetChange, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.preventRightClickTargetChange ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_PreventRightClickPvPAttack[] = "NP_PreventRightClickPvPAttack";
        CVarRegister(NP_PreventRightClickPvPAttack, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.preventRightClickPvPAttack ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_DoubleCastToEndChannelEarly[] = "NP_DoubleCastToEndChannelEarly";
        CVarRegister(NP_DoubleCastToEndChannelEarly, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.doubleCastToEndChannelEarly ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_QuickcastOnDoubleCast[] = "NP_QuickcastOnDoubleCast";
        CVarRegister(NP_QuickcastOnDoubleCast, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.quickcastOnDoubleCast ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_SpamProtectionEnabled[] = "NP_SpamProtectionEnabled";
        CVarRegister(NP_SpamProtectionEnabled, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.spamProtectionEnabled ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_PreserveGreaterDemonAutocast[] = "NP_PreserveGreaterDemonAutocast";
        CVarRegister(NP_PreserveGreaterDemonAutocast, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.preserveGreaterDemonAutocast ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_FelguardAutocastData[] = "NP_FelguardAutocastData";
        CVarRegister(NP_FelguardAutocastData, // name
                     nullptr, // help
                     0, // unk1
                     "", // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_DoomguardAutocastData[] = "NP_DoomguardAutocastData";
        CVarRegister(NP_DoomguardAutocastData, // name
                     nullptr, // help
                     0, // unk1
                     "", // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_InfernalAutocastData[] = "NP_InfernalAutocastData";
        CVarRegister(NP_InfernalAutocastData, // name
                     nullptr, // help
                     0, // unk1
                     "", // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ChannelLatencyReductionPercentage[] = "NP_ChannelLatencyReductionPercentage";
        CVarRegister(NP_ChannelLatencyReductionPercentage, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(gUserSettings.channelLatencyReductionPercentage).c_str(), // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_NameplateDistance[] = "NP_NameplateDistance";
        CVarRegister(NP_NameplateDistance, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(GetNameplateDistance()).c_str(), // use the game's DAT value as the default
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ChatBubbleDistance[] = "NP_ChatBubbleDistance";
        CVarRegister(NP_ChatBubbleDistance, // name
                     nullptr, // help
                     0, // unk1
                     std::to_string(GetChatBubbleDistance()).c_str(), // use game's value as default
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ChatBubblesWhisper[] = "NP_ChatBubblesWhisper";
        CVarRegister(NP_ChatBubblesWhisper, // name
                     nullptr, // help
                     0, // unk1
                     "0", // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ChatBubblesRaid[] = "NP_ChatBubblesRaid";
        CVarRegister(NP_ChatBubblesRaid, // name
                     nullptr, // help
                     0, // unk1
                     "0", // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_ChatBubblesBattleground[] = "NP_ChatBubblesBattleground";
        CVarRegister(NP_ChatBubblesBattleground, // name
                     nullptr, // help
                     0, // unk1
                     "0", // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        char NP_EnableLocalSetRaidTarget[] = "NP_EnableLocalSetRaidTarget";
        CVarRegister(NP_EnableLocalSetRaidTarget, // name
                     nullptr, // help
                     0, // unk1
                     gUserSettings.enableLocalSetRaidTarget ? defaultTrue : defaultFalse, // default value address
                     nullptr, // callback
                     1, // category
                     0, // unk2
                     0); // unk3

        // update from cvars
        loadUserVar("NP_QueueCastTimeSpells");
        loadUserVar("NP_QueueInstantSpells");
        loadUserVar("NP_QueueOnSwingSpells");
        loadUserVar("NP_QueueChannelingSpells");
        loadUserVar("NP_QueueTargetingSpells");
        loadUserVar("NP_QueueSpellsOnCooldown");

        loadUserVar("NP_InterruptChannelsOutsideQueueWindow");

        loadUserVar("NP_RetryServerRejectedSpells");
        loadUserVar("NP_QuickcastTargetingSpells");
        loadUserVar("NP_QuickcastOnDoubleCast");
        loadUserVar("NP_ReplaceMatchingNonGcdCategory");
        loadUserVar("NP_OptimizeBufferUsingPacketTimings");
        loadUserVar("NP_EnableLocalSetRaidTarget");

        loadUserVar("NP_PreventRightClickTargetChange");

        loadUserVar("NP_PreventRightClickPvPAttack");

        loadUserVar("NP_DoubleCastToEndChannelEarly");

        loadUserVar("NP_SpamProtectionEnabled");
        loadUserVar("NP_PreserveGreaterDemonAutocast");

        loadUserVar("NP_EnableUnitEventsPet");
        loadUserVar("NP_EnableUnitEventsParty");
        loadUserVar("NP_EnableUnitEventsRaid");
        loadUserVar("NP_EnableUnitEventsMouseover");
        loadUserVar("NP_EnableUnitEventsGuid");
        loadUserVar("NP_EnableUnitEventsGuidFiltering");

        loadUserVar("NP_EnableAuraCastEvents");
        loadUserVar("NP_EnableAutoAttackEvents");
        loadUserVar("NP_EnableSpellStartEvents");
        loadUserVar("NP_EnableSpellGoEvents");
        loadUserVar("NP_EnableSpellHealEvents");
        loadUserVar("NP_EnableSpellEnergizeEvents");
        loadUserVar("NP_PreventMountingWhenBuffCapped");
        loadUserVar("NP_EnableEnhancedTooltips");

        loadUserVar("NP_MinBufferTimeMs");
        loadUserVar("NP_NonGcdBufferTimeMs");
        loadUserVar("NP_MaxBufferIncreaseMs");

        loadUserVar("NP_SpellQueueWindowMs");
        loadUserVar("NP_ChannelQueueWindowMs");
        loadUserVar("NP_TargetingQueueWindowMs");
        loadUserVar("NP_OnSwingBufferCooldownMs");
        loadUserVar("NP_CooldownQueueWindowMs");

        loadUserVar("NP_ChannelLatencyReductionPercentage");

        loadUserVar("NP_NameplateDistance");
        loadUserVar("NP_ChatBubbleDistance");
        loadUserVar("EnableLocalSetRaidTarget");
        loadUserVar("NP_ChatBubblesBattleground");

        gBufferTimeMs = gUserSettings.minBufferTimeMs;
    }

    // Creates a hook on the function at offset and queues it for MH_ApplyQueued. FuncT is deduced from
    // both the hook and the variable that receives the original, so a hook whose signature or calling
    // convention differs from its target's typedef does not compile.
    template<typename FuncT>
    bool createHook(Offsets offset, FuncT hook, FuncT *original) {
        auto const target = reinterpret_cast<LPVOID>(static_cast<uintptr_t>(offset));

        auto status = MH_CreateHook(target, reinterpret_cast<LPVOID>(hook), reinterpret_cast<LPVOID *>(original));
        if (status == MH_OK) {
            status = MH_QueueEnableHook(target);
        }

        if (status != MH_OK) {
            DEBUG_LOG("Failed to hook 0x" << std::hex << static_cast<uint32_t>(offset) << std::dec << ": "
                << MH_StatusToString(status));
            return false;
        }
        return true;
    }

    // Runs on the game's main thread during startup (from SysMsgInitializeHook). Every hook is created and
    // queued first and then applied together, so a failure leaves the client without any of them.
    void initHooks() {
        DEBUG_LOG("=== Starting hook initialization ===");

        bool ok = true;
        ok &= createHook(Offsets::Script_SetCVar, &Script_SetCVarHook, &Script_SetCVarOriginal);
        ok &= createHook(Offsets::CGSpellBook_CastSpell, &CGSpellBook_CastSpellHook, &CGSpellBook_CastSpellOriginal);
        ok &= createHook(Offsets::CGActionBar_UseAction, &CGActionBar_UseActionHook, &CGActionBar_UseActionOriginal);
        ok &= createHook(Offsets::Spell_C_CastSpell, &Spell_C_CastSpellHook, &Spell_C_CastSpellOriginal);
        ok &= createHook(Offsets::SendCast, &SendCastHook, &SendCastOriginal);
        ok &= createHook(Offsets::CancelSpell, &CancelSpellHook, &CancelSpellOriginal);
        ok &= createHook(Offsets::CastResultHandler, &CastResultHandlerHook, &CastResultHandlerOriginal);
        ok &= createHook(Offsets::SpellStartHandler, &SpellStartHandlerHook, &SpellStartHandlerOriginal);
        ok &= createHook(Offsets::PeriodicAuraLogHandler, &PeriodicAuraLogHandlerHook, &PeriodicAuraLogHandlerOriginal);
        ok &= createHook(Offsets::SpellNonMeleeDmgLogHandler, &SpellNonMeleeDmgLogHandlerHook, &SpellNonMeleeDmgLogHandlerOriginal);
        ok &= createHook(Offsets::SpellChannelStartHandler, &SpellChannelStartHandlerHook, &SpellChannelStartHandlerOriginal);
        ok &= createHook(Offsets::SpellChannelUpdateHandler, &SpellChannelUpdateHandlerHook, &SpellChannelUpdateHandlerOriginal);
        ok &= createHook(Offsets::SpellHealingLogHandler, &SpellHealingLogHandlerHook, &SpellHealingLogHandlerOriginal);
        ok &= createHook(Offsets::SpellEnergizeLogHandler, &SpellEnergizeLogHandlerHook, &SpellEnergizeLogHandlerOriginal);
        ok &= createHook(Offsets::ProcResistHandler, &ProcResistHandlerHook, &ProcResistHandlerOriginal);
        ok &= createHook(Offsets::SpellLogMissHandler, &SpellLogMissHandlerHook, &SpellLogMissHandlerOriginal);
        ok &= createHook(Offsets::SpellOrDamageImmuneHandler, &SpellOrDamageImmuneHandlerHook, &SpellOrDamageImmuneHandlerOriginal);
        ok &= createHook(Offsets::UnitCombatLogDispelled, &UnitCombatLogDispelledHook, &UnitCombatLogDispelledOriginal);
        ok &= createHook(Offsets::SpellFailedOtherHandler, &SpellFailedOtherHandlerHook, &SpellFailedOtherHandlerOriginal);
        ok &= createHook(Offsets::Spell_C_SpellFailed, &Spell_C_SpellFailedHook, &Spell_C_SpellFailedOriginal);
        ok &= createHook(Offsets::SpellGo, &SpellGoHook, &SpellGoOriginal);
        ok &= createHook(Offsets::SpellDelayed, &SpellDelayedHook, &SpellDelayedOriginal);
        ok &= createHook(Offsets::GetGUIDFromName, &GetGUIDFromNameHook, &GetGUIDFromNameOriginal);
        ok &= createHook(Offsets::Script_CastSpellByName, &Script_CastSpellByNameHook, &Script_CastSpellByNameOriginal);
        ok &= createHook(Offsets::Script_SetRaidTarget, &Script_SetRaidTargetHook, &Script_SetRaidTargetOriginal);
        ok &= createHook(Offsets::Script_SpellTargetUnit, &Script_SpellTargetUnitHook, &Script_SpellTargetUnitOriginal);
        ok &= createHook(Offsets::Script_SpellStopCasting, &Script_SpellStopCastingHook, &Script_SpellStopCastingOriginal);
        ok &= createHook(Offsets::Spell_C_TargetSpell, &Spell_C_TargetSpellHook, &Spell_C_TargetSpellOriginal);
        ok &= createHook(Offsets::Spell_C_HandleTerrainClick, &Spell_C_HandleTerrainClickHook, &Spell_C_HandleTerrainClickOriginal);
        ok &= createHook(Offsets::CGWorldFrame_OnLayerTrackTerrain, &CGWorldFrame_OnLayerTrackTerrainHook, &CGWorldFrame_OnLayerTrackTerrainOriginal);
        ok &= createHook(Offsets::OnSpriteRightClick, &OnSpriteRightClickHook, &OnSpriteRightClickOriginal);
        ok &= createHook(Offsets::ISceneEndPtr, &ISceneEndHook, &ISceneEndOriginal);
        ok &= createHook(Offsets::InvalidFunctionPtrCheck, &InvalidFunctionPtrCheckHook, &InvalidFunctionPtrCheckOriginal);
        ok &= createHook(Offsets::GetSpellSlotFromLua, &GetSpellSlotFromLuaHook, &GetSpellSlotFromLuaOriginal);
        ok &= createHook(Offsets::CGUnit_C_OnAuraRemoved, &CGUnit_C_OnAuraRemovedHook, &CGUnit_C_OnAuraRemovedOriginal);
        ok &= createHook(Offsets::CGUnit_C_OnAuraAdded, &CGUnit_C_OnAuraAddedHook, &CGUnit_C_OnAuraAddedOriginal);
        ok &= createHook(Offsets::CGUnit_C_OnAuraStacksChanged, &CGUnit_C_OnAuraStacksChangedHook, &CGUnit_C_OnAuraStacksChangedOriginal);
        ok &= createHook(Offsets::UnitCombatLogUnitDead, &UnitCombatLogUnitDeadHook, &UnitCombatLogUnitDeadOriginal);
        ok &= createHook(Offsets::CGBuffBar_UpdateDuration, &CGBuffBar_UpdateDurationHook, &CGBuffBar_UpdateDurationOriginal);
        ok &= createHook(Offsets::AttackRoundInfo_ReadPacket, &AttackRoundInfo_ReadPacketHook, &AttackRoundInfo_ReadPacketOriginal);
        ok &= createHook(Offsets::CSimpleFrame_GetName, &CSimpleFrame_GetNameHook, &CSimpleFrame_GetNameOriginal);
        ok &= createHook(Offsets::CGUnit_C_AddChatBubble, &CGUnit_C_AddChatBubbleHook, &CGUnit_C_AddChatBubbleOriginal);
        ok &= createHook(Offsets::CSimpleTop_OnKeyDown, &CSimpleTop_OnKeyDownHook, &CSimpleTop_OnKeyDownOriginal);
        ok &= createHook(Offsets::CSimpleTop_OnKeyUp, &CSimpleTop_OnKeyUpHook, &CSimpleTop_OnKeyUpOriginal);
        ok &= createHook(Offsets::SendUnitSignal, &SendUnitSignalHook, &SendUnitSignalOriginal);
        ok &= createHook(Offsets::CGPetInfo_SetPet, &CGPetInfo_SetPetHook, &CGPetInfo_SetPetOriginal);
        ok &= createHook(Offsets::TogglePetSlotAutocast, &TogglePetSlotAutocastHook, &TogglePetSlotAutocastOriginal);
        ok &= createHook(Offsets::CGPetInfo_GetPetSpellAction, &CGPetInfo_GetPetSpellActionHook, &CGPetInfo_GetPetSpellActionOriginal);
        ok &= createHook(Offsets::CGPetInfo_SendPetAction, &CGPetInfo_SendPetActionHook, &CGPetInfo_SendPetActionOriginal);
        ok &= createHook(Offsets::CGGameUI_ShowCombatFeedback, &CGGameUI_ShowCombatFeedbackHook, &CGGameUI_ShowCombatFeedbackOriginal);
        ok &= createHook(Offsets::CGUnit_C_HandleEnvironmentDamage, &CGUnit_C_HandleEnvironmentDamageHook, &CGUnit_C_HandleEnvironmentDamageOriginal);
        ok &= createHook(Offsets::UnitCombatLogDamageShield, &UnitCombatLogDamageShieldHook, &UnitCombatLogDamageShieldOriginal);
        ok &= createHook(Offsets::CGTooltip_SetItem, &CGTooltip_SetItemHook, &CGTooltip_SetItemOriginal);
        ok &= createHook(Offsets::SpellParserParseText, &SpellParserParseTextHook, &SpellParserParseTextOriginal);
        ok &= createHook(Offsets::Player_LoadScriptFunctions, &Player_LoadScriptFunctionsHook, &Player_LoadScriptFunctionsOriginal);
        ok &= createHook(Offsets::Glue_LoadScriptFunctions, &Glue_LoadScriptFunctionsHook, &Glue_LoadScriptFunctionsOriginal);
        ok &= createHook(Offsets::FrameScript_CreateEvents, &FrameScript_CreateEventsHook, &FrameScript_CreateEventsOriginal);
        ok &= createHook(Offsets::FrameScript_Object_RegisterScriptEvent, &FrameScript_Object_RegisterScriptEventHook, &FrameScript_Object_RegisterScriptEventOriginal);
        ok &= createHook(Offsets::Framescript_SetEventCount, &Framescript_SetEventCountHook, &Framescript_SetEventCountOriginal);

        auto const applied = ok ? MH_ApplyQueued() : MH_UNKNOWN;
        if (applied != MH_OK) {
            DEBUG_LOG("Hook initialization failed, no hooks were applied: " << MH_StatusToString(applied));
            MessageBoxA(nullptr, "Nampower failed to install its hooks and is disabled. See the nampower debug log.",
                        "Nampower Error", MB_OK | MB_ICONERROR);
            return;
        }

        ApplyOnChatMessagePatch();

        DEBUG_LOG("=== All hooks initialized successfully ===");
    }

    void __fastcall SysMsgInitializeHook() {
        auto const sysMsgInitialize = SysMsgInitializeOriginal;
        sysMsgInitialize();
        std::call_once(initHooksFlag, []() {
            loadConfig();
            initHooks();
        });
    }

    void addCustomEvent(uint32_t code, char *name) {
        char **FrameScript_EventObject_Data = *reinterpret_cast<char ***>(Offsets::Framescript_EventObject_Data);

        auto SStrDupA = reinterpret_cast<char* (__stdcall *)(char *, char *, int)>(Offsets::SStrDupA);
        FrameScript_EventObject_Data[code * 4] = SStrDupA(name, name, 1308);

        DEBUG_LOG("Added custom event code:" << code << " " << name);
    }


    void initCustomEvents() {
        char SPELL_QUEUE_EVENT[] = "SPELL_QUEUE_EVENT";
        addCustomEvent(game::SPELL_QUEUE_EVENT, SPELL_QUEUE_EVENT);

        char SPELL_CAST_EVENT[] = "SPELL_CAST_EVENT";
        addCustomEvent(game::SPELL_CAST_EVENT, SPELL_CAST_EVENT);

        char SPELL_DAMAGE_EVENT_SELF[] = "SPELL_DAMAGE_EVENT_SELF";
        addCustomEvent(game::SPELL_DAMAGE_EVENT_SELF, SPELL_DAMAGE_EVENT_SELF);

        char SPELL_DAMAGE_EVENT_OTHER[] = "SPELL_DAMAGE_EVENT_OTHER";
        addCustomEvent(game::SPELL_DAMAGE_EVENT_OTHER, SPELL_DAMAGE_EVENT_OTHER);

        char DEBUFF_ADDED_SELF[] = "DEBUFF_ADDED_SELF";
        addCustomEvent(game::DEBUFF_ADDED_SELF, DEBUFF_ADDED_SELF);

        char DEBUFF_REMOVED_SELF[] = "DEBUFF_REMOVED_SELF";
        addCustomEvent(game::DEBUFF_REMOVED_SELF, DEBUFF_REMOVED_SELF);

        char DEBUFF_ADDED_OTHER[] = "DEBUFF_ADDED_OTHER";
        addCustomEvent(game::DEBUFF_ADDED_OTHER, DEBUFF_ADDED_OTHER);

        char DEBUFF_REMOVED_OTHER[] = "DEBUFF_REMOVED_OTHER";
        addCustomEvent(game::DEBUFF_REMOVED_OTHER, DEBUFF_REMOVED_OTHER);

        char BUFF_ADDED_SELF[] = "BUFF_ADDED_SELF";
        addCustomEvent(game::BUFF_ADDED_SELF, BUFF_ADDED_SELF);

        char BUFF_REMOVED_SELF[] = "BUFF_REMOVED_SELF";
        addCustomEvent(game::BUFF_REMOVED_SELF, BUFF_REMOVED_SELF);

        char BUFF_ADDED_OTHER[] = "BUFF_ADDED_OTHER";
        addCustomEvent(game::BUFF_ADDED_OTHER, BUFF_ADDED_OTHER);

        char BUFF_REMOVED_OTHER[] = "BUFF_REMOVED_OTHER";
        addCustomEvent(game::BUFF_REMOVED_OTHER, BUFF_REMOVED_OTHER);

        char UNIT_DIED[] = "UNIT_DIED";
        addCustomEvent(game::UNIT_DIED, UNIT_DIED);

        char AURA_CAST_ON_SELF[] = "AURA_CAST_ON_SELF";
        addCustomEvent(game::AURA_CAST_ON_SELF, AURA_CAST_ON_SELF);

        char AURA_CAST_ON_OTHER[] = "AURA_CAST_ON_OTHER";
        addCustomEvent(game::AURA_CAST_ON_OTHER, AURA_CAST_ON_OTHER);

        char AUTO_ATTACK_SELF[] = "AUTO_ATTACK_SELF";
        addCustomEvent(game::AUTO_ATTACK_SELF, AUTO_ATTACK_SELF);

        char AUTO_ATTACK_OTHER[] = "AUTO_ATTACK_OTHER";
        addCustomEvent(game::AUTO_ATTACK_OTHER, AUTO_ATTACK_OTHER);

        char SPELL_START_SELF[] = "SPELL_START_SELF";
        addCustomEvent(game::SPELL_START_SELF, SPELL_START_SELF);

        char SPELL_START_OTHER[] = "SPELL_START_OTHER";
        addCustomEvent(game::SPELL_START_OTHER, SPELL_START_OTHER);

        char SPELL_GO_SELF[] = "SPELL_GO_SELF";
        addCustomEvent(game::SPELL_GO_SELF, SPELL_GO_SELF);

        char SPELL_GO_OTHER[] = "SPELL_GO_OTHER";
        addCustomEvent(game::SPELL_GO_OTHER, SPELL_GO_OTHER);

        char SPELL_FAILED_SELF[] = "SPELL_FAILED_SELF";
        addCustomEvent(game::SPELL_FAILED_SELF, SPELL_FAILED_SELF);

        char SPELL_FAILED_OTHER[] = "SPELL_FAILED_OTHER";
        addCustomEvent(game::SPELL_FAILED_OTHER, SPELL_FAILED_OTHER);

        char SPELL_DELAYED_SELF[] = "SPELL_DELAYED_SELF";
        addCustomEvent(game::SPELL_DELAYED_SELF, SPELL_DELAYED_SELF);

        char SPELL_DELAYED_OTHER[] = "SPELL_DELAYED_OTHER";
        addCustomEvent(game::SPELL_DELAYED_OTHER, SPELL_DELAYED_OTHER);

        char SPELL_CHANNEL_START[] = "SPELL_CHANNEL_START";
        addCustomEvent(game::SPELL_CHANNEL_START, SPELL_CHANNEL_START);

        char SPELL_CHANNEL_UPDATE[] = "SPELL_CHANNEL_UPDATE";
        addCustomEvent(game::SPELL_CHANNEL_UPDATE, SPELL_CHANNEL_UPDATE);

        char SPELL_HEAL_BY_SELF[] = "SPELL_HEAL_BY_SELF";
        addCustomEvent(game::SPELL_HEAL_BY_SELF, SPELL_HEAL_BY_SELF);

        char SPELL_HEAL_BY_OTHER[] = "SPELL_HEAL_BY_OTHER";
        addCustomEvent(game::SPELL_HEAL_BY_OTHER, SPELL_HEAL_BY_OTHER);

        char SPELL_HEAL_ON_SELF[] = "SPELL_HEAL_ON_SELF";
        addCustomEvent(game::SPELL_HEAL_ON_SELF, SPELL_HEAL_ON_SELF);

        char SPELL_ENERGIZE_BY_SELF[] = "SPELL_ENERGIZE_BY_SELF";
        addCustomEvent(game::SPELL_ENERGIZE_BY_SELF, SPELL_ENERGIZE_BY_SELF);

        char SPELL_ENERGIZE_BY_OTHER[] = "SPELL_ENERGIZE_BY_OTHER";
        addCustomEvent(game::SPELL_ENERGIZE_BY_OTHER, SPELL_ENERGIZE_BY_OTHER);

        char SPELL_ENERGIZE_ON_SELF[] = "SPELL_ENERGIZE_ON_SELF";
        addCustomEvent(game::SPELL_ENERGIZE_ON_SELF, SPELL_ENERGIZE_ON_SELF);

        char BUFF_UPDATE_DURATION_SELF[] = "BUFF_UPDATE_DURATION_SELF";
        addCustomEvent(game::BUFF_UPDATE_DURATION_SELF, BUFF_UPDATE_DURATION_SELF);

        char DEBUFF_UPDATE_DURATION_SELF[] = "DEBUFF_UPDATE_DURATION_SELF";
        addCustomEvent(game::DEBUFF_UPDATE_DURATION_SELF, DEBUFF_UPDATE_DURATION_SELF);

        char SPELL_MISS_SELF[] = "SPELL_MISS_SELF";
        addCustomEvent(game::SPELL_MISS_SELF, SPELL_MISS_SELF);

        char SPELL_MISS_OTHER[] = "SPELL_MISS_OTHER";
        addCustomEvent(game::SPELL_MISS_OTHER, SPELL_MISS_OTHER);

        char UNIT_COMBAT_GUID[] = "UNIT_COMBAT_GUID";
        addCustomEvent(game::UNIT_COMBAT_GUID, UNIT_COMBAT_GUID);

        char UNIT_NAME_UPDATE_GUID[] = "UNIT_NAME_UPDATE_GUID";
        addCustomEvent(game::UNIT_NAME_UPDATE_GUID, UNIT_NAME_UPDATE_GUID);

        char UNIT_PORTRAIT_UPDATE_GUID[] = "UNIT_PORTRAIT_UPDATE_GUID";
        addCustomEvent(game::UNIT_PORTRAIT_UPDATE_GUID, UNIT_PORTRAIT_UPDATE_GUID);

        char UNIT_MODEL_CHANGED_GUID[] = "UNIT_MODEL_CHANGED_GUID";
        addCustomEvent(game::UNIT_MODEL_CHANGED_GUID, UNIT_MODEL_CHANGED_GUID);

        char UNIT_INVENTORY_CHANGED_GUID[] = "UNIT_INVENTORY_CHANGED_GUID";
        addCustomEvent(game::UNIT_INVENTORY_CHANGED_GUID, UNIT_INVENTORY_CHANGED_GUID);

        char UNIT_PET_GUID[] = "UNIT_PET_GUID";
        addCustomEvent(game::UNIT_PET_GUID, UNIT_PET_GUID);

        char UNIT_HEALTH_GUID[] = "UNIT_HEALTH_GUID";
        addCustomEvent(game::UNIT_HEALTH_GUID, UNIT_HEALTH_GUID);

        char UNIT_MANA_GUID[] = "UNIT_MANA_GUID";
        addCustomEvent(game::UNIT_MANA_GUID, UNIT_MANA_GUID);

        char UNIT_RAGE_GUID[] = "UNIT_RAGE_GUID";
        addCustomEvent(game::UNIT_RAGE_GUID, UNIT_RAGE_GUID);

        char UNIT_ENERGY_GUID[] = "UNIT_ENERGY_GUID";
        addCustomEvent(game::UNIT_ENERGY_GUID, UNIT_ENERGY_GUID);

        char UNIT_FLAGS_GUID[] = "UNIT_FLAGS_GUID";
        addCustomEvent(game::UNIT_FLAGS_GUID, UNIT_FLAGS_GUID);

        char UNIT_AURA_GUID[] = "UNIT_AURA_GUID";
        addCustomEvent(game::UNIT_AURA_GUID, UNIT_AURA_GUID);

        char UNIT_DYNAMIC_FLAGS_GUID[] = "UNIT_DYNAMIC_FLAGS_GUID";
        addCustomEvent(game::UNIT_DYNAMIC_FLAGS_GUID, UNIT_DYNAMIC_FLAGS_GUID);

        char PLAYER_GUILD_UPDATE_GUID[] = "PLAYER_GUILD_UPDATE_GUID";
        addCustomEvent(game::PLAYER_GUILD_UPDATE_GUID, PLAYER_GUILD_UPDATE_GUID);

        char KEY_DOWN[] = "KEY_DOWN";
        addCustomEvent(game::KEY_DOWN, KEY_DOWN);

        char KEY_UP[] = "KEY_UP";
        addCustomEvent(game::KEY_UP, KEY_UP);

        char ENVIRONMENTAL_DMG_SELF[] = "ENVIRONMENTAL_DMG_SELF";
        addCustomEvent(game::ENVIRONMENTAL_DMG_SELF, ENVIRONMENTAL_DMG_SELF);

        char ENVIRONMENTAL_DMG_OTHER[] = "ENVIRONMENTAL_DMG_OTHER";
        addCustomEvent(game::ENVIRONMENTAL_DMG_OTHER, ENVIRONMENTAL_DMG_OTHER);

        char DAMAGE_SHIELD_SELF[] = "DAMAGE_SHIELD_SELF";
        addCustomEvent(game::DAMAGE_SHIELD_SELF, DAMAGE_SHIELD_SELF);

        char DAMAGE_SHIELD_OTHER[] = "DAMAGE_SHIELD_OTHER";
        addCustomEvent(game::DAMAGE_SHIELD_OTHER, DAMAGE_SHIELD_OTHER);

        char SPELL_DISPEL_BY_SELF[] = "SPELL_DISPEL_BY_SELF";
        addCustomEvent(game::SPELL_DISPEL_BY_SELF, SPELL_DISPEL_BY_SELF);

        char SPELL_DISPEL_BY_OTHER[] = "SPELL_DISPEL_BY_OTHER";
        addCustomEvent(game::SPELL_DISPEL_BY_OTHER, SPELL_DISPEL_BY_OTHER);
    }

    void __fastcall FrameScript_CreateEventsHook(int param_1, uint32_t maxEventId) {
        auto const createEvents = FrameScript_CreateEventsOriginal;
        createEvents(param_1, maxEventId);

        if (maxEventId > 200) {
            initCustomEvents();
        }
    }

    void EnableEvents(void *thisPtr, const char *eventName) {
        if (!eventName || !*eventName) {
            return;
        }

        auto const addonOrFrameName = GetAddonOrFrameName(thisPtr);

        if (_stricmp(eventName, "AURA_CAST_ON_SELF") == 0 || _stricmp(eventName, "AURA_CAST_ON_OTHER") == 0) {
            if (!gUserSettings.enableAuraCastEvents) {
                gUserSettings.enableAuraCastEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        } else if (_stricmp(eventName, "AUTO_ATTACK_SELF") == 0 || _stricmp(eventName, "AUTO_ATTACK_OTHER") == 0) {
            if (!gUserSettings.enableAutoAttackEvents) {
                gUserSettings.enableAutoAttackEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        } else if (_stricmp(eventName, "SPELL_START_SELF") == 0 || _stricmp(eventName, "SPELL_START_OTHER") == 0) {
            if (!gUserSettings.enableSpellStartEvents) {
                gUserSettings.enableSpellStartEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        } else if (_stricmp(eventName, "SPELL_GO_SELF") == 0 || _stricmp(eventName, "SPELL_GO_OTHER") == 0) {
            if (!gUserSettings.enableSpellGoEvents) {
                gUserSettings.enableSpellGoEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        } else if (_stricmp(eventName, "SPELL_HEAL_BY_SELF") == 0 ||
                   _stricmp(eventName, "SPELL_HEAL_BY_OTHER") == 0 ||
                   _stricmp(eventName, "SPELL_HEAL_ON_SELF") == 0) {
            if (!gUserSettings.enableSpellHealEvents) {
                gUserSettings.enableSpellHealEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        } else if (_stricmp(eventName, "SPELL_ENERGIZE_BY_SELF") == 0 ||
                   _stricmp(eventName, "SPELL_ENERGIZE_BY_OTHER") == 0 ||
                   _stricmp(eventName, "SPELL_ENERGIZE_ON_SELF") == 0) {
            if (!gUserSettings.enableSpellEnergizeEvents) {
                gUserSettings.enableSpellEnergizeEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        } else if (_stricmp(eventName, "KEY_DOWN") == 0 || _stricmp(eventName, "KEY_UP") == 0) {
            if (!gUserSettings.enableKeyPressEvents) {
                gUserSettings.enableKeyPressEvents = true;
                DEBUG_LOG("RegisterScriptEvent enabled " << eventName << " for " << addonOrFrameName);
            }
        }
    }


    uint32_t __fastcall FrameScript_Object_RegisterScriptEventHook(void *thisPtr,
                                                        void *dummy_edx, char *eventName) {
        auto const registerScriptEvent = FrameScript_Object_RegisterScriptEventOriginal;
        auto const result = registerScriptEvent(thisPtr, dummy_edx, eventName);
        EnableEvents(thisPtr, eventName);
        return result;
    }

    void __fastcall Framescript_SetEventCountHook(void *thisPtr, void *dummy_edx,
                                       uint32_t count) {
        auto const setEventCount = Framescript_SetEventCountOriginal;

        if (count > 200) {
            DEBUG_LOG("Increasing event count from " << count << " to 700");
            count = 700; // extend to support additional custom events (this matches how superwow does it)
        }

        setEventCount(thisPtr, dummy_edx, count);
    }

    void __stdcall Player_LoadScriptFunctionsHook() {
        auto const loadScriptFunctions = Player_LoadScriptFunctionsOriginal;
        loadScriptFunctions();

        CleanupAllLuaTableRefs();
        ClearItemCaches();

        // register our own lua functions
        DEBUG_LOG("Registering Custom Lua functions");
        char queueSpellByName[] = "QueueSpellByName";
        RegisterLuaFunction(queueSpellByName, reinterpret_cast<uintptr_t *>(Script_QueueSpellByName));

        char castSpellByNameNoQueue[] = "CastSpellByNameNoQueue";
        RegisterLuaFunction(castSpellByNameNoQueue, reinterpret_cast<uintptr_t *>(Script_CastSpellByNameNoQueue));

        char castSpellNoQueue[] = "CastSpellNoQueue";
        RegisterLuaFunction(castSpellNoQueue, reinterpret_cast<uintptr_t *>(Script_CastSpellNoQueue));

        char queueScript[] = "QueueScript";
        RegisterLuaFunction(queueScript, reinterpret_cast<uintptr_t *>(Script_QueueScript));

        char isSpellInRange[] = "IsSpellInRange";
        RegisterLuaFunction(isSpellInRange, reinterpret_cast<uintptr_t *>(Script_IsSpellInRange));

        char isSpellUsable[] = "IsSpellUsable";
        RegisterLuaFunction(isSpellUsable, reinterpret_cast<uintptr_t *>(Script_IsSpellUsable));

        char getCurrentCastingInfo[] = "GetCurrentCastingInfo";
        RegisterLuaFunction(getCurrentCastingInfo, reinterpret_cast<uintptr_t *>(Script_GetCurrentCastingInfo));

        char getSpellIdForName[] = "GetSpellIdForName";
        RegisterLuaFunction(getSpellIdForName, reinterpret_cast<uintptr_t *>(Script_GetSpellIdForName));

        char getSpellNameAndRankForId[] = "GetSpellNameAndRankForId";
        RegisterLuaFunction(getSpellNameAndRankForId, reinterpret_cast<uintptr_t *>(Script_GetSpellNameAndRankForId));

        char getSpellSlotTypeIdForName[] = "GetSpellSlotTypeIdForName";
        RegisterLuaFunction(getSpellSlotTypeIdForName, reinterpret_cast<uintptr_t *>(Script_GetSpellSlotTypeIdForName));

        char channelStopCastingNextTick[] = "ChannelStopCastingNextTick";
        RegisterLuaFunction(channelStopCastingNextTick,
                            reinterpret_cast<uintptr_t *>(Script_ChannelStopCastingNextTick));

        char getNampowerVersion[] = "GetNampowerVersion";
        RegisterLuaFunction(getNampowerVersion, reinterpret_cast<uintptr_t *>(Script_GetNampowerVersion));

        char getItemILevel[] = "GetItemLevel";
        RegisterLuaFunction(getItemILevel, reinterpret_cast<uintptr_t *>(Script_GetItemLevel));

        // 2.14 additions
        char getItemStats[] = "GetItemStats";
        RegisterLuaFunction(getItemStats, reinterpret_cast<uintptr_t *>(Script_GetItemStats));

        // for private use only
        char startItemExport[] = "StartItemExport";
        RegisterLuaFunction(startItemExport, reinterpret_cast<uintptr_t *>(Script_StartItemExport));

        char getSpellRec[] = "GetSpellRec";
        RegisterLuaFunction(getSpellRec, reinterpret_cast<uintptr_t *>(Script_GetSpellRec));

        char getItemStatsField[] = "GetItemStatsField";
        RegisterLuaFunction(getItemStatsField, reinterpret_cast<uintptr_t *>(Script_GetItemStatsField));

        char getSpellRecField[] = "GetSpellRecField";
        RegisterLuaFunction(getSpellRecField, reinterpret_cast<uintptr_t *>(Script_GetSpellRecField));

        char getRaidTargets[] = "GetRaidTargets";
        RegisterLuaFunction(getRaidTargets, reinterpret_cast<uintptr_t *>(Script_GetRaidTargets));

        char getUnitData[] = "GetUnitData";
        RegisterLuaFunction(getUnitData, reinterpret_cast<uintptr_t *>(Script_GetUnitData));

        char getUnitField[] = "GetUnitField";
        RegisterLuaFunction(getUnitField, reinterpret_cast<uintptr_t *>(Script_GetUnitField));

        char getSpellModifiers[] = "GetSpellModifiers";
        RegisterLuaFunction(getSpellModifiers, reinterpret_cast<uintptr_t *>(Script_GetSpellModifiers));

        // 2.16 additions
        char findPlayerItemSlot[] = "FindPlayerItemSlot";
        RegisterLuaFunction(findPlayerItemSlot, reinterpret_cast<uintptr_t *>(Script_FindPlayerItemSlot));

        char getEquippedItems[] = "GetEquippedItems";
        RegisterLuaFunction(getEquippedItems, reinterpret_cast<uintptr_t *>(Script_GetEquippedItems));

        char getEquippedItem[] = "GetEquippedItem";
        RegisterLuaFunction(getEquippedItem, reinterpret_cast<uintptr_t *>(Script_GetEquippedItem));

        char getBagItems[] = "GetBagItems";
        RegisterLuaFunction(getBagItems, reinterpret_cast<uintptr_t *>(Script_GetBagItems));

        char getBagItem[] = "GetBagItem";
        RegisterLuaFunction(getBagItem, reinterpret_cast<uintptr_t *>(Script_GetBagItem));

        // 2.17 additions
        char GetCastInfo[] = "GetCastInfo";
        RegisterLuaFunction(GetCastInfo, reinterpret_cast<uintptr_t *>(Script_GetCastInfo));

        char getSpellIdCooldown[] = "GetSpellIdCooldown";
        RegisterLuaFunction(getSpellIdCooldown, reinterpret_cast<uintptr_t *>(Script_GetSpellIdCooldown));

        char getItemIdCooldown[] = "GetItemIdCooldown";
        RegisterLuaFunction(getItemIdCooldown, reinterpret_cast<uintptr_t *>(Script_GetItemIdCooldown));

        char getTrinketCooldown[] = "GetTrinketCooldown";
        RegisterLuaFunction(getTrinketCooldown, reinterpret_cast<uintptr_t *>(Script_GetTrinketCooldown));

        // 2.19 additions
        char useItemIdOrName[] = "UseItemIdOrName";
        RegisterLuaFunction(useItemIdOrName, reinterpret_cast<uintptr_t *>(Script_UseItemIdOrName));

        char useTrinket[] = "UseTrinket";
        RegisterLuaFunction(useTrinket, reinterpret_cast<uintptr_t *>(Script_UseTrinket));

        char getTrinkets[] = "GetTrinkets";
        RegisterLuaFunction(getTrinkets, reinterpret_cast<uintptr_t *>(Script_GetTrinkets));

        char disenchantAll[] = "DisenchantAll";
        RegisterLuaFunction(disenchantAll, reinterpret_cast<uintptr_t *>(Script_DisenchantAll));

        char getItemIconTexture[] = "GetItemIconTexture";
        RegisterLuaFunction(getItemIconTexture, reinterpret_cast<uintptr_t *>(Script_GetItemIconTexture));

        char getSpellIconTexture[] = "GetSpellIconTexture";
        RegisterLuaFunction(getSpellIconTexture, reinterpret_cast<uintptr_t *>(Script_GetSpellIconTexture));

        char getAmmo[] = "GetAmmo";
        RegisterLuaFunction(getAmmo, reinterpret_cast<uintptr_t *>(Script_GetAmmo));

        char getPlayerAuraDuration[] = "GetPlayerAuraDuration";
        RegisterLuaFunction(getPlayerAuraDuration, reinterpret_cast<uintptr_t *>(Script_GetPlayerAuraDuration));

        char cancelPlayerAuraSlot[] = "CancelPlayerAuraSlot";
        RegisterLuaFunction(cancelPlayerAuraSlot, reinterpret_cast<uintptr_t *>(Script_CancelPlayerAuraSlot));

        char cancelPlayerAuraSpellId[] = "CancelPlayerAuraSpellId";
        RegisterLuaFunction(cancelPlayerAuraSpellId, reinterpret_cast<uintptr_t *>(Script_CancelPlayerAuraSpellId));

        char getSpellPower[] = "GetSpellPower";
        RegisterLuaFunction(getSpellPower, reinterpret_cast<uintptr_t *>(Script_GetSpellPower));

        char getSpellDuration[] = "GetSpellDuration";
        RegisterLuaFunction(getSpellDuration, reinterpret_cast<uintptr_t *>(Script_GetSpellDuration));

        char getSpellRangeData[] = "GetSpellRangeData";
        RegisterLuaFunction(getSpellRangeData, reinterpret_cast<uintptr_t *>(Script_GetSpellRangeData));

        char learnTalentRank[] = "LearnTalentRank";
        RegisterLuaFunction(learnTalentRank, reinterpret_cast<uintptr_t *>(Script_LearnTalentRank));

        char playerIsMoving[] = "PlayerIsMoving";
        RegisterLuaFunction(playerIsMoving, reinterpret_cast<uintptr_t *>(Script_PlayerIsMoving));

        char playerIsRooted[] = "PlayerIsRooted";
        RegisterLuaFunction(playerIsRooted, reinterpret_cast<uintptr_t *>(Script_PlayerIsRooted));

        char playerIsSwimming[] = "PlayerIsSwimming";
        RegisterLuaFunction(playerIsSwimming, reinterpret_cast<uintptr_t *>(Script_PlayerIsSwimming));

        char setMouseoverUnit[] = "SetMouseoverUnit";
        RegisterLuaFunction(setMouseoverUnit, reinterpret_cast<uintptr_t *>(Script_SetMouseoverUnit));

        char setLocalRaidTargetIndex[] = "SetLocalRaidTargetIndex";
        RegisterLuaFunction(setLocalRaidTargetIndex, reinterpret_cast<uintptr_t *>(Script_SetLocalRaidTargetIndex));

        char getUnitGUID[] = "GetUnitGUID";
        RegisterLuaFunction(getUnitGUID, reinterpret_cast<uintptr_t *>(Script_GetUnitGUID));

        char isAuraHidden[] = "IsAuraHidden";
        RegisterLuaFunction(isAuraHidden, reinterpret_cast<uintptr_t *>(Script_IsAuraHidden));

        char combatLogFlush[] = "CombatLogFlush";
        RegisterLuaFunction(combatLogFlush, reinterpret_cast<uintptr_t *>(Script_CombatLogFlush));

        char writeCustomFile[] = "WriteCustomFile";
        RegisterLuaFunction(writeCustomFile, reinterpret_cast<uintptr_t *>(Script_WriteCustomFile));

        char readCustomFile[] = "ReadCustomFile";
        RegisterLuaFunction(readCustomFile, reinterpret_cast<uintptr_t *>(Script_ReadCustomFile));

        char customFileExists[] = "CustomFileExists";
        RegisterLuaFunction(customFileExists, reinterpret_cast<uintptr_t *>(Script_CustomFileExists));

        char importFile[] = "ImportFile";
        RegisterLuaFunction(importFile, reinterpret_cast<uintptr_t *>(Script_ImportFile));

        char exportFile[] = "ExportFile";
        RegisterLuaFunction(exportFile, reinterpret_cast<uintptr_t *>(Script_ExportFile));

        char executeCustomLuaFile[] = "ExecuteCustomLuaFile";
        RegisterLuaFunction(executeCustomLuaFile, reinterpret_cast<uintptr_t *>(Script_ExecuteCustomLuaFile));

        char getQuestLogQuestIds[] = "GetQuestLogQuestIds";
        RegisterLuaFunction(getQuestLogQuestIds, reinterpret_cast<uintptr_t *>(Script_GetQuestLogQuestIds));

        char getQuestDialogQuestId[] = "GetQuestDialogQuestId";
        RegisterLuaFunction(getQuestDialogQuestId, reinterpret_cast<uintptr_t *>(Script_GetQuestDialogQuestId));
    }

    void __stdcall Glue_LoadScriptFunctionsHook() {
        auto const loadScriptFunctions = Glue_LoadScriptFunctionsOriginal;
        loadScriptFunctions();

        DEBUG_LOG("Registering Glue Lua functions");

        char writeCustomFile[] = "WriteCustomFile";
        RegisterLuaFunction(writeCustomFile, reinterpret_cast<uintptr_t *>(Script_WriteCustomFile));

        char readCustomFile[] = "ReadCustomFile";
        RegisterLuaFunction(readCustomFile, reinterpret_cast<uintptr_t *>(Script_ReadCustomFile));

        char customFileExists[] = "CustomFileExists";
        RegisterLuaFunction(customFileExists, reinterpret_cast<uintptr_t *>(Script_CustomFileExists));

        char importFile[] = "ImportFile";
        RegisterLuaFunction(importFile, reinterpret_cast<uintptr_t *>(Script_ImportFile));

        char exportFile[] = "ExportFile";
        RegisterLuaFunction(exportFile, reinterpret_cast<uintptr_t *>(Script_ExportFile));

        char executeCustomLuaFile[] = "ExecuteCustomLuaFile";
        RegisterLuaFunction(executeCustomLuaFile, reinterpret_cast<uintptr_t *>(Script_ExecuteCustomLuaFile));

        char encryptPassword[] = "EncryptPassword";
        RegisterLuaFunction(encryptPassword, reinterpret_cast<uintptr_t *>(Script_EncryptPassword));

        char encryptedServerLogin[] = "EncryptedServerLogin";
        RegisterLuaFunction(encryptedServerLogin, reinterpret_cast<uintptr_t *>(Script_EncryptedServerLogin));
    }

    // Hooks WowSysMessageOutput::Initialize, which the client calls early in startup on its main thread;
    // SysMsgInitializeHook then opens the debug log and installs every other hook.
    bool load() {
        return MH_Initialize() == MH_OK &&
               createHook(Offsets::WowSysMessageOutputInitialize, &SysMsgInitializeHook, &SysMsgInitializeOriginal) &&
               MH_ApplyQueued() == MH_OK;
    }
}

// Called by VanillaFixes on the game's main thread after injection, outside the loader lock.
extern "C" __declspec(dllexport) uint32_t Load() {
    static const bool loaded = Nampower::load();
    if (!loaded) {
        MessageBoxA(nullptr, "Nampower failed to install its startup hook and is disabled.", "Nampower Error",
                    MB_OK | MB_ICONERROR);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

// Hooks stay in place when the process exits: removing them freezes every thread, and code that still
// runs during exit may call a hooked function. An unload by FreeLibrary (reserved == nullptr) removes
// them, because their code goes away with the DLL.
extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_DETACH && reserved == nullptr) {
        MH_Uninitialize();
    }
    return TRUE;
}
