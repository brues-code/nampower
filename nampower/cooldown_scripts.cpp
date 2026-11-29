#include "main.hpp"

#include "helper.hpp"
#include "game.hpp"
#include "items.hpp"
#include "lua_refs.hpp"
#include "offsets.hpp"

#include <cstddef>
#include <cstring>

#include "cooldown.hpp"
#include "registration.hpp"

namespace Nampower {
    // Reusable table reference to reduce memory allocations
    static int cooldownDetailTableRef = LUA_REFNIL;

    // the item spell trigger of an on-use spell
    constexpr int32_t kItemSpellTriggerOnUse = 0;

    static_assert(offsetof(game::SpellRec, Category) == 0x8, "SpellRec::Category");
    static_assert(offsetof(game::SpellRec, Effect) == 0xF4, "SpellRec::Effect");
    static_assert(offsetof(game::SpellRec, StartRecoveryCategory) == 0x274, "SpellRec::StartRecoveryCategory");
    static_assert(offsetof(game::ItemStats_C, m_spellID) == 0x11C, "ItemStats_C::m_spellID");
    static_assert(offsetof(game::ItemStats_C, m_spellTrigger) == 0x130, "ItemStats_C::m_spellTrigger");
    static_assert(offsetof(game::ItemStats_C, m_spellCategory) == 0x16C, "ItemStats_C::m_spellCategory");

    // The first entry of the player's spell history list, or nullptr when it is empty. SpellHistory::GetCooldown
    // (0x6E13E0) reads the head at +8 and takes a null or low-bit-tagged pointer as the end of the list.
    game::SpellHistoryEntry *GetSpellHistoryHead() {
        auto const head = *reinterpret_cast<uintptr_t *>(static_cast<uintptr_t>(Offsets::SpellHistories) + 8);
        return (head & 0x1) ? nullptr : reinterpret_cast<game::SpellHistoryEntry *>(head);
    }

    // True when a SpellCategory record has flag 2, whose cooldowns SpellHistory::GetCooldown applies to every spell
    static bool IsCategorySharedByAllSpells(uint32_t category) {
        auto const maxId = *reinterpret_cast<int32_t *>(Offsets::SpellCategoryDBMaxId);
        if (static_cast<int32_t>(category) < 0 || static_cast<int32_t>(category) > maxId) {
            return false;
        }

        auto const records = *reinterpret_cast<uintptr_t **>(Offsets::SpellCategoryDBArray);
        auto const record = records[category];
        return record != 0 && (*reinterpret_cast<const uint32_t *>(record + 4) & 2) != 0;
    }

    // The cooldown of a spell, or of an item's spell, leg by leg as SpellHistory::GetCooldown (0x6E13E0) reads
    // them. A held spell or category leg shows its whole time as remaining, starting now.
    CooldownDetail GetCooldownFromSpellHistory(uint32_t spellId, uint32_t itemId) {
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

        // an item's spell slot naming the spell with a positive category replaces the spell's, the last one winning
        auto category = spellRec->Category;
        if (itemId != 0) {
            if (auto const itemStats = GetItemStats(itemId)) {
                for (int i = 0; i < 5; ++i) {
                    if (static_cast<uint32_t>(itemStats->m_spellID[i]) == spellId && itemStats->m_spellCategory[i] > 0) {
                        category = static_cast<uint32_t>(itemStats->m_spellCategory[i]);
                    }
                }
            }
        }
        auto const startRecoveryCategory = spellRec->StartRecoveryCategory;

        detail.categoryId = category;
        detail.gcdCategoryId = startRecoveryCategory;

        // the client keeps no cooldown for these effects
        if (spellRec->Effect[0] == game::SPELL_EFFECT_ATTACK || spellRec->Effect[0] == game::SPELL_EFFECT_TRADE_SKILL) {
            return detail;
        }

        auto const now = GetTime();

        for (auto entry = GetSpellHistoryHead();
             entry && ((reinterpret_cast<uintptr_t>(entry) & 0x1) == 0);
             entry = reinterpret_cast<game::SpellHistoryEntry *>(entry->field4_0x4)) {
            // Individual spell cooldown
            if (entry->spellID == spellId && entry->itemID == itemId &&
                (entry->recoveryTime != 0 || entry->onHold)) {
                auto const start = entry->onHold ? now : entry->recoveryStart;
                auto const remaining = entry->onHold ? entry->recoveryTime
                                                     : RemainingMs(start + entry->recoveryTime, now);

                if (remaining > detail.individualRemainingMs) {
                    detail.individualStartMs = start;
                    detail.individualDurationMs = entry->recoveryTime;
                    detail.individualRemainingMs = remaining;
                    detail.isOnIndividualCooldown = true;
                }
            }

            // Category cooldown: the spell's category, or a category every spell shares
            if (entry->categoryRecoveryTime != 0 &&
                ((entry->category != 0 && entry->category == category) ||
                 IsCategorySharedByAllSpells(entry->category))) {
                auto const start = entry->onHold ? now : entry->categoryRecoveryStart;
                auto const remaining = entry->onHold ? entry->categoryRecoveryTime
                                                     : RemainingMs(start + entry->categoryRecoveryTime, now);

                if (remaining > detail.categoryRemainingMs) {
                    detail.categoryId = entry->category;
                    detail.categoryStartMs = start;
                    detail.categoryDurationMs = entry->categoryRecoveryTime;
                    detail.categoryRemainingMs = remaining;
                    detail.isOnCategoryCooldown = true;
                }
            }

            // GCD category cooldown, which runs from the record's start whether or not it is held
            if (entry->startRecoveryCategory == startRecoveryCategory && entry->startRecoveryTime != 0) {
                auto const remaining = RemainingMs(entry->recoveryStart + entry->startRecoveryTime, now);

                if (remaining > detail.gcdCategoryRemainingMs) {
                    detail.gcdCategoryId = entry->startRecoveryCategory;
                    detail.gcdCategoryStartMs = entry->recoveryStart;
                    detail.gcdCategoryDurationMs = entry->startRecoveryTime;
                    detail.gcdCategoryRemainingMs = remaining;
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
            if (static_cast<uint32_t>(itemStats->m_spellID[i]) != spellId) {
                continue;
            }

            auto detail = GetCooldownFromSpellHistory(spellId, itemId);

            // an item's cooldown of -1 leaves the spell's
            if (itemStats->m_spellCooldown[i] >= 0) {
                detail.individualDurationMs = static_cast<uint32_t>(itemStats->m_spellCooldown[i]);
            }
            if (itemStats->m_spellCategoryCooldown[i] >= 0) {
                detail.categoryDurationMs = static_cast<uint32_t>(itemStats->m_spellCategoryCooldown[i]);
            }

            if (itemStats->m_spellTrigger[i] == kItemSpellTriggerOnUse) {
                detail.itemHasActiveSpell = true;
                detail.itemActiveSpellId = spellId;
            } else {
                // an equip or proc effect starts no global cooldown
                detail.gcdCategoryDurationMs = 0;
                detail.gcdCategoryId = 0;
            }

            return detail;
        }

        return CooldownDetail{};
    }

    CooldownDetail GetItemCooldownDetail(uint32_t itemId) {
        // the item's first on-use spell, as GetItemCooldown (0x6E2ED0) picks it
        if (auto const itemStats = GetItemStats(itemId)) {
            for (int i = 0; i < 5; ++i) {
                if (itemStats->m_spellID[i] > 0 && itemStats->m_spellTrigger[i] == kItemSpellTriggerOnUse) {
                    return GetItemSpellCooldownDetail(itemId, static_cast<uint32_t>(itemStats->m_spellID[i]));
                }
            }
        }

        CooldownDetail detail{};
        detail.itemId = itemId;
        return detail;
    }

    uint32_t __fastcall Script_GetSpellIdCooldown(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetSpellIdCooldown(spellId)");
            return 0;
        }

        uint32_t spellId = static_cast<uint32_t>(lua_tonumber(luaState, 1));

        auto const cooldown = GetCooldownFromSpellHistory(spellId, 0);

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

        // an empty slot, or a trinket that is not equipped
        if (!item) {
            lua_pushnumber(luaState, -1);
            return 1;
        }

        auto const cooldown = GetItemCooldownDetail(game::GetItemId(item));

        PushCooldownDetailTable(luaState, cooldown);
        return 1;
    }

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"GetSpellIdCooldown", &Script_GetSpellIdCooldown},
        {"GetItemIdCooldown", &Script_GetItemIdCooldown},
        {"GetTrinketCooldown", &Script_GetTrinketCooldown},
    };
}
