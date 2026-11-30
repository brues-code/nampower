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

    // True when the Lua argument at paramIndex is a nonzero number, asking for a table of the caller's own
    bool LuaCopyRequested(uintptr_t *luaState, int paramIndex);

    // Pushes a new table for a copy, else the reusable table of tableRef
    void PushResultTable(uintptr_t *luaState, bool copy, int &tableRef);

    // Sets entries count + 1 to lastCount of the array table on top of the stack to nil, the entries left from a
    // longer array, and sets lastCount to count
    void ClearStaleArrayEntries(uintptr_t *luaState, uint32_t count, uint32_t &lastCount);
}
