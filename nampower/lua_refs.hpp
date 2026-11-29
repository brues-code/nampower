//
// Created for Lua table reference management
//

#pragma once

#include <cstdint>

namespace Nampower {
    // Pushes the table tableRef refers to, creating it first while tableRef is unset (LUA_REFNIL or 0)
    void GetTableRef(uintptr_t* luaState, int& tableRef);

    // Unsets every tableRef GetTableRef has set, for a Lua state the client is about to replace (/reload)
    void CleanupAllLuaTableRefs();
}
