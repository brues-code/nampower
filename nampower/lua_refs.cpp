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

    void CleanupAllLuaTableRefs() {
        DEBUG_LOG("Clearing all LUA table references");
        for (auto tableRefPtr : registeredTableRefs) {
            *tableRefPtr = LUA_REFNIL;
        }
        registeredTableRefs.clear();
    }
}
