//
// Created by pmacc on 9/21/2024.
//

#include "items.hpp"
#include "offsets.hpp"
#include "logging.hpp"
#include "helper.hpp"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>

#include "dbc_fields.hpp"

namespace Nampower {
    // Item data caches for change detection
    std::array<std::array<CachedItemData, MAX_BAG_SLOTS>, MAX_BAGS> bagItemDataCache{};
    std::array<CachedItemData, MAX_EQUIPPED_SLOTS> equippedItemDataCache{};
    std::array<std::array<CachedTrinketData, MAX_BAG_SLOTS>, MAX_BAGS> bagTrinketDataCache{};
    std::array<CachedTrinketData, MAX_EQUIPPED_SLOTS> equippedTrinketDataCache{};

    // Global dictionary to store itemId -> ItemStats_C mappings
    static std::unordered_map<uint32_t, game::ItemStats_C *> itemStatsCache;

    // Local cache for item name lookups
    static std::unordered_map<std::string, uint32_t> itemNameToIdCache;

    auto const getRow = reinterpret_cast<DBCache_ItemCacheDBGetRowT>(Offsets::DBCache_ItemCacheDBGetRow);
    auto const itemCache = reinterpret_cast<void *>(Offsets::ItemDBCache);

    void ClearItemCaches() {
        // Clear all item data caches (called on UI reload)
        for (auto& bagCache : bagItemDataCache) {
            bagCache.fill(CachedItemData());
        }
        equippedItemDataCache.fill(CachedItemData());
        for (auto& bagCache : bagTrinketDataCache) {
            bagCache.fill(CachedTrinketData());
        }
        equippedTrinketDataCache.fill(CachedTrinketData());
    }

    std::string ToLowerCase(const char *str) {
        std::string result;
        if (!str) return result;

        while (*str) {
            result += static_cast<char>(tolower(*str));
            ++str;
        }
        return result;
    }

    uint32_t GetItemIdFromCache(const char *itemName) {
        if (!itemName) return 0;

        std::string lowerName = ToLowerCase(itemName);
        auto it = itemNameToIdCache.find(lowerName);
        if (it != itemNameToIdCache.end()) {
            return it->second;
        }
        return 0;
    }

    void CacheItemNameToId(const char *itemName, uint32_t itemId) {
        if (!itemName || itemId == 0) return;

        std::string lowerName = ToLowerCase(itemName);
        itemNameToIdCache[lowerName] = itemId;
    }

    bool DoesItemMatch(uint32_t itemId, uint32_t searchItemId, const char *searchItemName) {
        if (searchItemId != 0) {
            return itemId == searchItemId;
        }

        if (searchItemName) {
            auto itemStats = GetItemStats(itemId);
            if (itemStats && itemStats->m_displayName[0]) {
                bool matches = _stricmp(itemStats->m_displayName[0], searchItemName) == 0;
                if (matches) {
                    CacheItemNameToId(searchItemName, itemId);
                }
                return matches;
            }
        }

        return false;
    }

    uintptr_t *GetBagPtrFromContainer(uintptr_t *containerPtr) {
        auto vftable = game::GetObjectVFTable(containerPtr);
        using GetBagPtrT = uintptr_t * (__thiscall *)(uintptr_t *);
        auto getBagPtrFunc = reinterpret_cast<GetBagPtrT>(vftable[4]);
        return getBagPtrFunc(containerPtr);
    }

    PlayerItemSearchResult FindPlayerItem(uint32_t searchItemId, const char *searchItemName) {
        PlayerItemSearchResult result{};

        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
        auto const getContainerGuid = reinterpret_cast<GetContainerGuidT>(Offsets::GetContainerGuid);

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);
        if (!playerUnit) {
            return result;
        }

        auto inventory = game::GetPlayerInventoryPtr(playerUnit);

        auto matchesItem = [&](game::CGItem_C *item) {
            return item && DoesItemMatch(game::GetItemId(item), searchItemId, searchItemName);
        };

        for (uint32_t slot = 0; slot <= 18; slot++) {
            auto item = getBagItem(inventory, slot);
            if (matchesItem(item)) {
                result.item = item;
                result.bagIndex = EQUIPPED_BAG_INDEX;
                result.slot = slot;
                return result;
            }
        }

        for (uint32_t slot = 23; slot <= 38; slot++) {
            auto item = getBagItem(inventory, slot);
            if (matchesItem(item)) {
                result.item = item;
                result.bagIndex = 0;
                result.slot = slot;
                return result;
            }
        }

        for (int32_t bagIndex = 1; bagIndex <= 4; bagIndex++) {
            uint64_t containerGuid = getContainerGuid(bagIndex - 1);
            if (containerGuid == 0) continue;

            auto containerPtr = game::ClntObjMgrObjectPtr(game::TYPEMASK_CONTAINER, containerGuid);
            if (!containerPtr) continue;

            auto bagPtr = GetBagPtrFromContainer(containerPtr);
            if (!bagPtr) continue;

            auto bagSize = *bagPtr;
            for (uint32_t slot = 0; slot < bagSize; slot++) {
                auto item = getBagItem(bagPtr, slot);
                if (matchesItem(item)) {
                    result.item = item;
                    result.bagIndex = bagIndex;
                    result.slot = slot;
                    return result;
                }
            }
        }

        uint64_t bankGuid = *reinterpret_cast<uint64_t *>(Offsets::BankGuid);
        if (bankGuid > 0) {
            for (uint32_t slot = 39; slot <= 62; slot++) {
                auto item = getBagItem(inventory, slot);
                if (matchesItem(item)) {
                    result.item = item;
                    result.bagIndex = BANK_BAG_INDEX;
                    result.slot = slot;
                    return result;
                }
            }

            for (int32_t bagIndex = 5; bagIndex <= 10; bagIndex++) {
                uint64_t containerGuid = getContainerGuid(bagIndex - 1); // bagIndex 5-10 maps to container 4-9
                if (containerGuid == 0) continue;

                auto containerPtr = game::ClntObjMgrObjectPtr(game::TYPEMASK_CONTAINER, containerGuid);
                if (!containerPtr) continue;

                auto bagPtr = GetBagPtrFromContainer(containerPtr);
                if (!bagPtr) continue;

                auto bagSize = *bagPtr;
                for (uint32_t slot = 0; slot < bagSize; slot++) {
                    auto item = getBagItem(bagPtr, slot);
                    if (matchesItem(item)) {
                        result.item = item;
                        result.bagIndex = bagIndex;
                        result.slot = slot;
                        return result;
                    }
                }
            }
        }

        for (uint32_t slot = 81; slot <= 96; slot++) {
            auto item = getBagItem(inventory, slot);
            if (matchesItem(item)) {
                result.item = item;
                result.bagIndex = KEYRING_BAG_INDEX;
                result.slot = slot;
                return result;
            }
        }

        return result;
    }

    PlayerItemSearchResult FindPlayerDisenchantItem(uint32_t qualityBitmask, bool includeSoulbound) {
        PlayerItemSearchResult result{};

        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
        auto const getContainerGuid = reinterpret_cast<GetContainerGuidT>(Offsets::GetContainerGuid);

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);
        if (!playerUnit) {
            return result;
        }

        auto inventory = game::GetPlayerInventoryPtr(playerUnit);

        auto const itemIsQuestOrSoulbound = reinterpret_cast<CGItem_C_ItemIsQuestOrSoulboundT>(
            Offsets::CGItem_C_ItemIsQuestOrSoulbound);

        auto matchesItem = [&](game::CGItem_C *item) {
            if (!item) {
                return false;
            }

            uint32_t itemId = game::GetItemId(item);
            auto *itemStats = GetItemStats(itemId);
            if (!itemStats) {
                return false;
            }

            // Always skip quest items (check by class or startQuestID)
            if (itemStats->m_class == game::ITEM_CLASS_QUEST || itemStats->m_startQuestID > 0) {
                return false;
            }

            // Skip soulbound items only if includeSoulbound is false
            if (!includeSoulbound && itemIsQuestOrSoulbound(item)) {
                return false;
            }

            // Check if item is weapon or armor
            if (itemStats->m_class != game::ITEM_CLASS_WEAPON &&
                itemStats->m_class != game::ITEM_CLASS_ARMOR) {
                return false;
            }

            // Check if item quality matches the bitmask
            uint32_t qualityBit = 0;
            if (itemStats->m_quality == game::ITEM_QUALITY_UNCOMMON) {
                qualityBit = 0x01;  // Green
            } else if (itemStats->m_quality == game::ITEM_QUALITY_RARE) {
                qualityBit = 0x02;  // Blue
            } else if (itemStats->m_quality == game::ITEM_QUALITY_EPIC) {
                qualityBit = 0x04;  // Purple
            }

            if ((qualityBitmask & qualityBit) == 0) {
                return false;
            }

            return true;
        };

        // Skip equipped gear slots (0-18) - only search bags

        for (uint32_t slot = 23; slot <= 38; slot++) {
            auto item = getBagItem(inventory, slot);
            if (matchesItem(item)) {
                result.item = item;
                result.bagIndex = 0;
                result.slot = slot;
                return result;
            }
        }

        for (int32_t bagIndex = 1; bagIndex <= 4; bagIndex++) {
            uint64_t containerGuid = getContainerGuid(bagIndex - 1);
            if (containerGuid == 0) continue;

            auto containerPtr = game::ClntObjMgrObjectPtr(game::TYPEMASK_CONTAINER, containerGuid);
            if (!containerPtr) continue;

            auto bagPtr = GetBagPtrFromContainer(containerPtr);
            if (!bagPtr) continue;

            auto bagSize = *bagPtr;
            for (uint32_t slot = 0; slot < bagSize; slot++) {
                auto item = getBagItem(bagPtr, slot);
                if (matchesItem(item)) {
                    result.item = item;
                    result.bagIndex = bagIndex;
                    result.slot = slot;
                    return result;
                }
            }
        }

        // don't search bank

        return result;
    }

    // Callback function for DBCache
    void __fastcall ItemStatsCallback(uint32_t itemId, const uint64_t *ownerGuid, void *userData, bool resultFlag) {
        if (resultFlag) {
            uint64_t guid;
            auto itemStats = getRow(itemCache, itemId, &guid, &ItemStatsCallback, nullptr, false);
            if (itemStats) {
                // Store in cache
                DEBUG_LOG("Added itemId " << itemId);
                itemStatsCache[itemId] = reinterpret_cast<game::ItemStats_C *>(itemStats);
            } else {
                DEBUG_LOG("Still missing " << itemId);
            }
        }
    }

    // Caches the item's stats, or asks the server for them; ItemStatsCallback caches them when they arrive
    static void LoadItem(uint32_t itemId) {
        if (itemStatsCache.count(itemId) != 0) {
            return;
        }

        uint64_t guid;
        if (auto const itemStats = getRow(itemCache, itemId, &guid, &ItemStatsCallback, nullptr, true)) {
            itemStatsCache[itemId] = reinterpret_cast<game::ItemStats_C *>(itemStats);
        }
    }

    game::ItemStats_C *GetItemStats(uint32_t itemId) {
        // Load item if not cached
        LoadItem(itemId);

        auto it = itemStatsCache.find(itemId);
        if (it != itemStatsCache.end()) {
            return it->second;
        }
        return nullptr;
    }
}
