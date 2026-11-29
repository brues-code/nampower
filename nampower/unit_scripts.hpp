//
// Created by pmacc on 4/7/2026.
//

#pragma once

#include <Windows.h>
#include "main.hpp"

namespace Nampower {
    uint32_t Script_GetRaidTargets(uintptr_t *luaState);
    uint32_t Script_GetUnitData(uintptr_t *luaState);
    uint32_t Script_GetUnitField(uintptr_t *luaState);
    uint32_t Script_SetMouseoverUnit(uintptr_t *luaState);
    uint32_t Script_SetLocalRaidTargetIndex(uintptr_t *luaState);

    extern LuaScriptT Script_SetRaidTargetOriginal;
    uint32_t __fastcall Script_SetRaidTargetHook(uintptr_t *luaState);
    uint32_t Script_GetUnitGUID(uintptr_t *luaState);

    extern LuaScriptT CSimpleFrame_GetNameOriginal;
    uint32_t __fastcall CSimpleFrame_GetNameHook(uintptr_t *luaState);

    extern GetGUIDFromNameT GetGUIDFromNameOriginal;
    uint64_t __fastcall GetGUIDFromNameHook(const char *nameStr);
}
