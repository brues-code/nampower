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
#include "custom_events.hpp"
#include "settings.hpp"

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

    const char *GetStringCvar(const char *cvar) {
        auto const cvarLookup = reinterpret_cast<CVarLookupT>(Offsets::CVarLookup);
        auto *cvarPtr = cvarLookup(cvar);
        if (!cvarPtr) {
            return nullptr;
        }

        return cvarPtr->m_stringValue;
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

    // Starts the clock GetTime counts from and opens the debug log, rotating the previous logs
    void initLogging() {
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

        DEBUG_LOG("Loading nampower v" << MAJOR_VERSION << "." << MINOR_VERSION << "." << PATCH_VERSION
            << (DEVELOPMENT_BUILD ? " (development build)" : ""));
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
    bool initHooks() {
        DEBUG_LOG("=== Starting hook initialization ===");

        bool ok = true;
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
            return false;
        }

        ApplyOnChatMessagePatch();

        DEBUG_LOG("=== All hooks initialized successfully ===");
        return true;
    }

    void __fastcall SysMsgInitializeHook() {
        auto const sysMsgInitialize = SysMsgInitializeOriginal;
        sysMsgInitialize();
        std::call_once(initHooksFlag, []() {
            initLogging();
            // the settings' change callback needs the InvalidFunctionPtrCheck hook
            if (initHooks()) {
                RegisterSettings();
            }
        });
    }

    void __fastcall FrameScript_CreateEventsHook(int param_1, uint32_t maxEventId) {
        auto const createEvents = FrameScript_CreateEventsOriginal;
        createEvents(param_1, maxEventId);

        ForgetCustomEventSlots();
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
        // before the original looks the name up, so it finds nampower's events
        ClaimCustomEventSlots();

        auto const registerScriptEvent = FrameScript_Object_RegisterScriptEventOriginal;
        auto const result = registerScriptEvent(thisPtr, dummy_edx, eventName);
        EnableEvents(thisPtr, eventName);
        return result;
    }

    void __fastcall Framescript_SetEventCountHook(void *thisPtr, void *dummy_edx,
                                       uint32_t count) {
        auto const setEventCount = Framescript_SetEventCountOriginal;

        if (count > 200) {
            // room for the custom events, which claim free records past the in-game names (custom_events.cpp);
            // SuperWoW raises the count to the same 700
            DEBUG_LOG("Increasing event count from " << count << " to 700");
            count = 700;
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
