//
// Created by pmacc on 1/8/2025.
//

#include "custom_events.hpp"
#include "misc_scripts.hpp"
#include "logging.hpp"
#include "offsets.hpp"
#include "helper.hpp"
#include "auras.hpp"
#include "registration.hpp"
#include <cstring>
#include <string>

namespace Nampower {
    using CSimpleTop_OnKeyDownT = bool (__fastcall *)(EVENT_DATA_KEY *param_1, int param_2);
    using CSimpleTop_OnKeyUpT = bool (__fastcall *)(EVENT_DATA_KEY *param_1, int param_2);

    CSimpleTop_OnKeyDownT CSimpleTop_OnKeyDownOriginal = nullptr;
    CSimpleTop_OnKeyUpT CSimpleTop_OnKeyUpOriginal = nullptr;

    namespace {
        // a copy, because Lua may collect the argument's string before the script runs
        std::string queuedScript;
        int gScriptPriority = 1;
    }

    uint32_t __fastcall Script_GetNampowerVersion(uintptr_t *luaState) {
        lua_pushnumber(luaState, MAJOR_VERSION);
        lua_pushnumber(luaState, MINOR_VERSION);
        lua_pushnumber(luaState, PATCH_VERSION);

        return 3;
    }

    uint32_t __fastcall Script_QueueScript(uintptr_t *luaState) {
        auto const currentTime = GetTime();
        auto effectiveCastEndMs = EffectiveCastEndMs();
        auto remainingEffectiveCastTime = RemainingMs(effectiveCastEndMs, currentTime);
        auto remainingGcd = RemainingMs(gCastData.gcdEndMs, currentTime);
        auto inSpellQueueWindow = InSpellQueueWindow(remainingEffectiveCastTime, remainingGcd, false);

        // processQueues runs a queued script only at priority 1, 2 or 3
        auto const priority = lua_isnumber(luaState, 2) ? LuaToInt32(luaState, 2) : 1;
        if (priority < 1 || priority > 3) {
            luaL_error(luaState, "QueueScript: priority must be 1, 2 or 3");
            return 0;
        }

        if (inSpellQueueWindow) {
            // check if valid string
            if (lua_isstring(luaState, 1)) {
                auto script = lua_tostring(luaState, 1);

                if (script != nullptr && strlen(script) > 0) {
                    // save the script to be run later
                    queuedScript = script;
                    gScriptPriority = priority;
                    DEBUG_LOG("Queuing script priority " << gScriptPriority << ": " << queuedScript);
                }
            } else {
                DEBUG_LOG("Invalid script");
                luaL_error(luaState, "Usage: QueueScript(\"script\", (optional)priority)");
            }
        } else {
            // just call regular runscript
            auto const runScript = reinterpret_cast<LuaScriptT >(Offsets::Script_RunScript);
            return runScript(luaState);
        }

        return 0;
    }

    bool RunQueuedScript(int priority) {
        if (!queuedScript.empty() && gScriptPriority == priority) {
            auto currentTime = GetTime();

            // once both the cast and the gcd are over
            if (Reached(LaterMs(EffectiveCastEndMs(), gCastData.gcdEndMs), currentTime)) {
                DEBUG_LOG("Running queued script priority " << gScriptPriority << ": " << queuedScript);
                // the script may queue another one
                auto const script = std::move(queuedScript);
                queuedScript.clear();
                gScriptPriority = 1;
                // runs as a chunk named "Unused" under the error handler
                using ExecuteStringT = void (__fastcall *)(const char *code, const char *name);
                reinterpret_cast<ExecuteStringT>(Offsets::FrameScript_ExecuteString)(script.c_str(), "Unused");
                return true;
            }
        }

        return false;
    }

    uint32_t __fastcall Script_IsAuraHidden(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            luaL_error(luaState, "Usage: IsAuraHidden(spellId)");
            return 0;
        }

        auto const spellId = LuaToUInt32(luaState, 1);
        PushLuaBool(luaState, IsAuraHiddenForLua(spellId));
        return 1;
    }

    uint32_t __fastcall Script_CombatLogFlush(uintptr_t *luaState) {
        auto const slogFlush = reinterpret_cast<void(__stdcall *)(uint32_t)>(Offsets::SLogFlush);
        auto const combatLogFileHandle = *reinterpret_cast<uint32_t *>(Offsets::CombatLogFileHandle);
        slogFlush(combatLogFileHandle);

        return 0;
    }

    void EmitKeyEvent(CustomEvent event, EVENT_DATA_KEY *keyData) {
        if (keyData == nullptr || !CustomEventHasListeners(event)) {
            return;
        }

        FireCustomEvent(
            event,
            keyData->key,
            keyData->metaKeyState,
            keyData->repeat,
            keyData->time);
    }

    bool __fastcall CSimpleTop_OnKeyDownHook(EVENT_DATA_KEY *keyData, int param_2) {
        auto const onKeyDown = CSimpleTop_OnKeyDownOriginal;
        auto result = onKeyDown(keyData, param_2);

        EmitKeyEvent(CustomEvent::KEY_DOWN, keyData);

        return result;
    }

    bool __fastcall CSimpleTop_OnKeyUpHook(EVENT_DATA_KEY *keyData, int param_2) {
        auto const onKeyUp = CSimpleTop_OnKeyUpOriginal;
        auto result = onKeyUp(keyData, param_2);

        EmitKeyEvent(CustomEvent::KEY_UP, keyData);

        return result;
    }

    const HookRegistration kHooks[] = {
        {Offsets::CSimpleTop_OnKeyDown, &CSimpleTop_OnKeyDownHook, &CSimpleTop_OnKeyDownOriginal},
        {Offsets::CSimpleTop_OnKeyUp, &CSimpleTop_OnKeyUpHook, &CSimpleTop_OnKeyUpOriginal},
    };

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"QueueScript", &Script_QueueScript},
        {"GetNampowerVersion", &Script_GetNampowerVersion},
        {"IsAuraHidden", &Script_IsAuraHidden},
        {"CombatLogFlush", &Script_CombatLogFlush},
    };
}
