#include "main.hpp"

#include "helper.hpp"
#include "game.hpp"
#include "items.hpp"
#include "lua_refs.hpp"
#include "offsets.hpp"

#include <cstring>

#include "cooldown.hpp"
#include "registration.hpp"

namespace Nampower {
    // Reusable table reference to reduce memory allocations
    static int cooldownDetailTableRef = LUA_REFNIL;

    static uint32_t GetNonNegativeItemCooldownMs(int32_t durationMs) {
        return durationMs > 0 ? static_cast<uint32_t>(durationMs) : 0;
    }

    // The first entry of the player's spell history list, or nullptr when it is empty. SpellHistory::GetCooldown
    // (0x6E13E0) reads the head at +8 and takes a null or low-bit-tagged pointer as the end of the list.
    game::SpellHistoryEntry *GetSpellHistoryHead() {
        auto const head = *reinterpret_cast<uintptr_t *>(static_cast<uintptr_t>(Offsets::SpellHistories) + 8);
        return (head & 0x1) ? nullptr : reinterpret_cast<game::SpellHistoryEntry *>(head);
    }

    CooldownDetail GetCooldownFromSpellHistory(uint32_t spellId, uint32_t itemId, uint32_t itemCategoryOverride) {
        CooldownDetail detail{};

        auto const spellRec = game::GetSpellInfo(spellId);
        if (!spellRec) {
            return detail;
        }

        detail.itemId = itemId;

        // Set base durations from spell record so we know what they are even if not on cooldown
        detail.individualDurationMs = spellRec->RecoveryTime;
        detail.categoryDurationMs = spellRec->CategoryRecoveryTime;
        detail.gcdCategoryDurationMs = spellRec->StartRecoveryTime;

        auto const category = itemCategoryOverride ? itemCategoryOverride : spellRec->Category;
        auto const startRecoveryCategory = spellRec->StartRecoveryCategory;

        detail.categoryId = category;
        detail.gcdCategoryId = startRecoveryCategory;

        auto const now = static_cast<uint32_t>(GetWowTimeMs() & 0xFFFFFFFF); // get bottom 32 bits of time in ms

        int entryCount = 0;
        for (auto entry = GetSpellHistoryHead();
             entry && ((reinterpret_cast<uintptr_t>(entry) & 0x1) == 0);
             entry = reinterpret_cast<game::SpellHistoryEntry *>(entry->field4_0x4)) {
            // Individual spell cooldown
            if (entry->spellID == spellId && entry->itemID == itemId &&
                (entry->recoveryTime != 0 || entry->onHold)) {
                auto end = entry->onHold
                               ? uint64_t(now) + entry->recoveryTime
                               : uint64_t(entry->recoveryStart) + entry->recoveryTime;

                if (end > now) {
                    detail.individualStartMs = entry->onHold ? now : entry->recoveryStart;
                    detail.individualDurationMs = entry->recoveryTime;
                    detail.individualRemainingMs = static_cast<uint32_t>(end - now);
                    detail.isOnIndividualCooldown = true;
                }
            }

            // Category cooldown
            if (entry->categoryRecoveryTime != 0 && entry->category == category && category != 0) {
                auto start = entry->onHold ? now : entry->categoryRecoveryStart;
                auto end = uint64_t(start) + entry->categoryRecoveryTime;

                if (end > now) {
                    detail.categoryId = entry->category;
                    detail.categoryStartMs = start;
                    detail.categoryDurationMs = entry->categoryRecoveryTime;
                    detail.categoryRemainingMs = static_cast<uint32_t>(end - now);
                    detail.isOnCategoryCooldown = true;
                }
            }

            // GCD category cooldown (startRecoveryCategory)
            if (entry->startRecoveryCategory == startRecoveryCategory && entry->startRecoveryTime != 0 &&
                startRecoveryCategory != 0) {
                auto start = entry->onHold ? now : entry->recoveryStart;
                auto end = entry->onHold
                               ? uint64_t(now) + entry->startRecoveryTime
                               : uint64_t(entry->recoveryStart) + entry->startRecoveryTime;

                if (end > now) {
                    detail.gcdCategoryId = entry->startRecoveryCategory;
                    detail.gcdCategoryStartMs = start;
                    detail.gcdCategoryDurationMs = entry->startRecoveryTime;
                    detail.gcdCategoryRemainingMs = static_cast<uint32_t>(end - now);
                    detail.isOnGcdCategoryCooldown = true;
                }
            }
        }

        // Calculate overall cooldown status
        detail.isOnCooldown = detail.isOnIndividualCooldown || detail.isOnCategoryCooldown || detail.
                              isOnGcdCategoryCooldown;

        // Find the maximum remaining cooldown
        detail.cooldownRemainingMs = detail.individualRemainingMs;
        if (detail.categoryRemainingMs > detail.cooldownRemainingMs) {
            detail.cooldownRemainingMs = detail.categoryRemainingMs;
        }
        if (detail.gcdCategoryRemainingMs > detail.cooldownRemainingMs) {
            detail.cooldownRemainingMs = detail.gcdCategoryRemainingMs;
        }

        return detail;
    }

    void PushCooldownDetailTable(uintptr_t *luaState, const CooldownDetail &detail) {




        // Get or create reusable table
        GetTableRef(luaState, cooldownDetailTableRef);

        // Overall cooldown status
        PushTableValue(luaState, "isOnCooldown", detail.isOnCooldown ? 1 : 0);
        PushTableValue(luaState, "cooldownRemainingMs", detail.cooldownRemainingMs);
        PushTableValue(luaState, "itemId", detail.itemId);
        PushTableValue(luaState, "itemHasActiveSpell", detail.itemHasActiveSpell ? 1 : 0);
        PushTableValue(luaState, "itemActiveSpellId", detail.itemActiveSpellId);

        // Individual cooldown
        PushTableValue(luaState, "individualStartS", detail.individualStartMs / 1000.0);
        PushTableValue(luaState, "individualDurationMs", detail.individualDurationMs);
        PushTableValue(luaState, "individualRemainingMs", detail.individualRemainingMs);
        PushTableValue(luaState, "isOnIndividualCooldown", detail.isOnIndividualCooldown ? 1 : 0);

        // Category cooldown
        PushTableValue(luaState, "categoryId", detail.categoryId);
        PushTableValue(luaState, "categoryStartS", detail.categoryStartMs / 1000.0);
        PushTableValue(luaState, "categoryDurationMs", detail.categoryDurationMs);
        PushTableValue(luaState, "categoryRemainingMs", detail.categoryRemainingMs);
        PushTableValue(luaState, "isOnCategoryCooldown", detail.isOnCategoryCooldown ? 1 : 0);

        // GCD category cooldown
        PushTableValue(luaState, "gcdCategoryId", detail.gcdCategoryId);
        PushTableValue(luaState, "gcdCategoryStartS", detail.gcdCategoryStartMs / 1000.0);
        PushTableValue(luaState, "gcdCategoryDurationMs", detail.gcdCategoryDurationMs);
        PushTableValue(luaState, "gcdCategoryRemainingMs", detail.gcdCategoryRemainingMs);
        PushTableValue(luaState, "isOnGcdCategoryCooldown", detail.isOnGcdCategoryCooldown ? 1 : 0);
    }

    CooldownDetail GetItemSpellCooldownDetail(uint32_t itemId, uint32_t spellId) {
        auto *itemStats = GetItemStats(itemId);

        if (!itemStats || spellId == 0) {
            return CooldownDetail{};
        }

        for (int i = 0; i < 5; ++i) {
            if (itemStats->m_spellID[i] != spellId) {
                continue;
            }

            auto const categoryOverride = static_cast<uint32_t>(itemStats->m_spellCategory[i]);
            auto detail = GetCooldownFromSpellHistory(spellId, itemId, categoryOverride);
            auto const spellCooldownMs = GetNonNegativeItemCooldownMs(itemStats->m_spellCooldown[i]);
            auto const spellCategoryCooldownMs = GetNonNegativeItemCooldownMs(itemStats->m_spellCategoryCooldown[i]);

            if (spellCooldownMs > 0 || spellCategoryCooldownMs > 0) {
                detail.itemHasActiveSpell = true;
                detail.itemActiveSpellId = spellId;
                detail.individualDurationMs = spellCooldownMs;
                detail.categoryDurationMs = spellCategoryCooldownMs;
            } else {
                // Passive/on-equip effects can share a spell record but don't expose an item-use cooldown.
                detail.gcdCategoryDurationMs = 0;
                detail.gcdCategoryId = 0;
            }

            return detail;
        }

        return CooldownDetail{};
    }

    CooldownDetail GetItemCooldownDetail(uint32_t itemId) {
        auto *itemStats = GetItemStats(itemId);

        CooldownDetail activeCooldownDetail{};
        uint32_t longestCooldownMs = 0;

        if (itemStats) {
            for (int i = 0; i < 5; ++i) {
                auto const spellId = static_cast<uint32_t>(itemStats->m_spellID[i]);
                if (spellId == 0) {
                    continue;
                }

                auto const detail = GetItemSpellCooldownDetail(itemId, spellId);

                if (detail.cooldownRemainingMs >= longestCooldownMs) {
                    activeCooldownDetail = detail;
                    longestCooldownMs = detail.cooldownRemainingMs;
                }
            }
        }

        return activeCooldownDetail;
    }

    uint32_t __fastcall Script_GetSpellIdCooldown(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetSpellIdCooldown(spellId)");
            return 0;
        }

        uint32_t spellId = static_cast<uint32_t>(lua_tonumber(luaState, 1));

        auto const cooldown = GetCooldownFromSpellHistory(spellId, 0, 0);

        PushCooldownDetailTable(luaState, cooldown);
        return 1;
    }

    uint32_t __fastcall Script_GetItemIdCooldown(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetItemIdCooldown(itemId)");
            return 0;
        }

        auto const itemId = static_cast<uint32_t>(lua_tonumber(luaState, 1));

        // Item cooldowns rely on the associated spell entries being in the history with the item id set.
        auto const cooldown = GetItemCooldownDetail(itemId);

        PushCooldownDetailTable(luaState, cooldown);
        return 1;
    }

    static bool TrinketMatches(uint32_t itemId, uint32_t searchItemId, const char *searchItemName) {
        if (searchItemId != 0) {
            return itemId == searchItemId;
        }

        if (searchItemName) {
            auto itemStats = GetItemStats(itemId);
            if (itemStats && itemStats->m_displayName[0]) {
                return _stricmp(itemStats->m_displayName[0], searchItemName) == 0;
            }
        }

        return false;
    }

    uint32_t __fastcall Script_GetTrinketCooldown(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) && !lua_isstring(luaState, 1)) {
            lua_error(luaState, "Usage: GetTrinketCooldown(slot|itemIdOrName)");
            return 0;
        }

        uint32_t trinketInvSlot = 0;
        uint32_t searchItemId = 0;
        const char *searchItemName = nullptr;

        if (lua_isnumber(luaState, 1)) {
            auto param = static_cast<uint32_t>(lua_tonumber(luaState, 1));
            if (param == 1 || param == 13) {
                trinketInvSlot = 12;
            } else if (param == 2 || param == 14) {
                trinketInvSlot = 13;
            } else {
                searchItemId = param;
            }
        } else {
            searchItemName = lua_tostring(luaState, 1);
        }

        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);
        if (!playerUnit) {
            lua_pushnumber(luaState, -1);
            return 1;
        }

        auto inventory = game::GetPlayerInventoryPtr(playerUnit);

        game::CGItem_C *item = nullptr;

        if (trinketInvSlot == 12 || trinketInvSlot == 13) {
            item = getBagItem(inventory, trinketInvSlot);
        } else {
            for (uint32_t invSlot: {12u, 13u}) {
                auto candidate = getBagItem(inventory, invSlot);
                if (candidate && TrinketMatches(game::GetItemId(candidate), searchItemId, searchItemName)) {
                    item = candidate;
                    break;
                }
            }
        }

        // if looking for trinket by name and not equipped, search bags to try to find item id
        if (!item && searchItemName != nullptr) {
            // look for item name in bags
            auto result = FindPlayerItem(0, searchItemName);
            if (result.found()) {
                searchItemId = game::GetItemId(result.item);
            }
        }

        uint32_t itemId = (item) ? game::GetItemId(item) : searchItemId;
        auto const cooldown = GetItemCooldownDetail(itemId);

        PushCooldownDetailTable(luaState, cooldown);
        return 1;
    }

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"GetSpellIdCooldown", &Script_GetSpellIdCooldown},
        {"GetItemIdCooldown", &Script_GetItemIdCooldown},
        {"GetTrinketCooldown", &Script_GetTrinketCooldown},
    };
}
