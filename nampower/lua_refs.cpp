#include "lua_refs.hpp"
#include "helper.hpp"
#include "logging.hpp"
#include <vector>

namespace Nampower {
    // the refs GetTableRef has set; each joins once, when it is set, and cleanup unsets them all
    static std::vector<int*> registeredTableRefs;

    void GetTableRef(uintptr_t* luaState, int& tableRef) {
        // Create table if needed and push onto stack
        // Check for both LUA_REFNIL (-2) and 0 (default array initialization)
        if (tableRef == LUA_REFNIL || tableRef == 0) {
            registeredTableRefs.push_back(&tableRef);

            lua_newtable(luaState);
            tableRef = luaL_ref(luaState, LUA_REGISTRYINDEX);
        }
        lua_rawgeti(luaState, LUA_REGISTRYINDEX, tableRef);
    }

    bool LuaCopyRequested(uintptr_t *luaState, int paramIndex) {
        return lua_isnumber(luaState, paramIndex) && static_cast<int>(lua_tonumber(luaState, paramIndex)) != 0;
    }

    void PushResultTable(uintptr_t *luaState, bool copy, int &tableRef) {
        if (copy) {
            lua_newtable(luaState);
        } else {
            GetTableRef(luaState, tableRef);
        }
    }

    void ClearStaleArrayEntries(uintptr_t *luaState, uint32_t count, uint32_t &lastCount) {
        for (auto i = count; i < lastCount; ++i) {
            lua_pushnumber(luaState, static_cast<double>(i + 1));
            lua_pushnil(luaState);
            lua_settable(luaState, -3);
        }
        lastCount = count;
    }

    void CleanupAllLuaTableRefs() {
        DEBUG_LOG("Clearing all LUA table references");
        for (auto tableRefPtr : registeredTableRefs) {
            *tableRefPtr = LUA_REFNIL;
        }
        registeredTableRefs.clear();
    }
}
