//
// Created by pmacc on 1/8/2025.
//

#pragma once

#include <Windows.h>
#include "main.hpp"

namespace Nampower {
    uint32_t Script_GetNampowerVersion(uintptr_t *luaState);

    uint32_t Script_QueueScript(uintptr_t *luaState);

    bool RunQueuedScript(int priority);

    uint32_t Script_IsAuraHidden(uintptr_t *luaState);
    uint32_t Script_CombatLogFlush(uintptr_t *luaState);

    extern CSimpleTop_OnKeyDownT CSimpleTop_OnKeyDownOriginal;
    bool __fastcall CSimpleTop_OnKeyDownHook(EVENT_DATA_KEY *keyData, int param_2);

    extern CSimpleTop_OnKeyUpT CSimpleTop_OnKeyUpOriginal;
    bool __fastcall CSimpleTop_OnKeyUpHook(EVENT_DATA_KEY *keyData, int param_2);
}
