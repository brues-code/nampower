//
// Quest log and dialog quest ID Lua APIs.
//

#include "main.hpp"

#include "offsets.hpp"
#include "helper.hpp"
#include "lua_refs.hpp"
#include "registration.hpp"

namespace Nampower {
    enum class QuestDialogKind : uint32_t {
        GREETING = 0,
        DETAIL = 1,
        PROGRESS = 2,
        COMPLETE = 3,
    };

    // a row of the quest log window's display list, in display order
    struct QuestLogRow {
        int32_t id; // the quest id, or a header's zone or sort id
        int32_t questSlot;
        int32_t isHeader;
        int32_t expiryLatch;
    };

    static constexpr uint32_t kQuestLogMaxRows = 40;
    static int questLogQuestIdsTableRef = LUA_REFNIL;
    static uint32_t questLogQuestIdsCount = 0;

    // the quest the open quest giver panel shows, or 0. The kind and quest id stay after the panel closes; the
    // giver's GUID is cleared then.
    static uint32_t GetQuestDialogQuestIdRaw() {
        if (*reinterpret_cast<uint64_t *>(Offsets::QuestDialogGiverGuid) == 0) {
            return 0;
        }

        auto const kind = *reinterpret_cast<uint32_t *>(Offsets::QuestDialogState);
        if (kind < static_cast<uint32_t>(QuestDialogKind::DETAIL) ||
            kind > static_cast<uint32_t>(QuestDialogKind::COMPLETE)) {
            return 0;
        }

        return *reinterpret_cast<uint32_t *>(Offsets::QuestDialogCurrentQuestId);
    }

    uint32_t __fastcall Script_GetQuestLogQuestIds(uintptr_t *luaState) {
        bool useCopy = false;
        if (lua_isnumber(luaState, 1)) {
            useCopy = static_cast<int>(lua_tonumber(luaState, 1)) != 0;
        }

        if (useCopy) {
            lua_newtable(luaState);
        } else {
            GetTableRef(luaState, questLogQuestIdsTableRef);
        }

        auto rowCount = *reinterpret_cast<uint32_t *>(Offsets::QuestLogEntryCount);
        if (rowCount > kQuestLogMaxRows) {
            rowCount = kQuestLogMaxRows;
        }
        auto const *rows = reinterpret_cast<const QuestLogRow *>(Offsets::QuestLogEntries);

        uint32_t questCount = 0;
        for (uint32_t i = 0; i < rowCount; ++i) {
            if (rows[i].isHeader != 0) {
                continue;
            }

            ++questCount;
            lua_pushnumber(luaState, static_cast<double>(questCount));
            lua_pushnumber(luaState, static_cast<double>(rows[i].id));
            lua_settable(luaState, -3);
        }

        if (!useCopy) {
            for (uint32_t i = questCount + 1; i <= questLogQuestIdsCount; ++i) {
                lua_pushnumber(luaState, static_cast<double>(i));
                lua_pushnil(luaState);
                lua_settable(luaState, -3);
            }
            questLogQuestIdsCount = questCount;
        }

        return 1;
    }

    uint32_t __fastcall Script_GetQuestDialogQuestId(uintptr_t *luaState) {
        auto const questId = GetQuestDialogQuestIdRaw();
        if (questId == 0) {
            lua_pushnil(luaState);
        } else {
            lua_pushnumber(luaState, static_cast<double>(questId));
        }

        return 1;
    }

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"GetQuestLogQuestIds", &Script_GetQuestLogQuestIds},
        {"GetQuestDialogQuestId", &Script_GetQuestDialogQuestId},
    };
}
