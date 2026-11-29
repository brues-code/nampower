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

    uintptr_t *GetPlayerInventory() {
        auto const playerUnit = game::GetObjectPtr(game::ClntObjMgrGetActivePlayerGuid());
        return playerUnit ? game::GetPlayerInventoryPtr(playerUnit) : nullptr;
    }

    uintptr_t *GetEquippedBag(int32_t bagIndex) {
        // bag slots 1-10 are the client's containers 0-9
        auto const getContainerGuid = reinterpret_cast<GetContainerGuidT>(Offsets::GetContainerGuid);
        auto const containerGuid = getContainerGuid(bagIndex - 1);
        if (containerGuid == 0) {
            return nullptr;
        }

        auto const containerPtr = game::ClntObjMgrObjectPtr(game::TYPEMASK_CONTAINER, containerGuid);
        return containerPtr ? GetBagPtrFromContainer(containerPtr) : nullptr;
    }

    bool BankIsOpen() {
        return *reinterpret_cast<uint64_t *>(Offsets::BankGuid) != 0;
    }

    PlayerItemSearchResult FindPlayerItem(uint32_t searchItemId, const char *searchItemName) {
        auto const matches = [&](game::CGItem_C *item) {
            return DoesItemMatch(game::GetItemId(item), searchItemId, searchItemName);
        };

        auto result = FindItemInBags({EQUIPPED_BAG_INDEX, 0, 1, 2, 3, 4}, matches);
        if (!result.found() && BankIsOpen()) {
            result = FindItemInBags({BANK_BAG_INDEX, 5, 6, 7, 8, 9, 10}, matches);
        }
        if (!result.found()) {
            result = FindItemInBags({KEYRING_BAG_INDEX}, matches);
        }
        return result;
    }

    // the bags only: neither equipped items nor the bank
    PlayerItemSearchResult FindPlayerDisenchantItem(uint32_t qualityBitmask, bool includeSoulbound) {
        auto const itemIsQuestOrSoulbound = reinterpret_cast<CGItem_C_ItemIsQuestOrSoulboundT>(
            Offsets::CGItem_C_ItemIsQuestOrSoulbound);

        return FindItemInBags({0, 1, 2, 3, 4}, [&](game::CGItem_C *item) {
            auto const *itemStats = GetItemStats(game::GetItemId(item));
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

            if (itemStats->m_class != game::ITEM_CLASS_WEAPON && itemStats->m_class != game::ITEM_CLASS_ARMOR) {
                return false;
            }

            // qualityBitmask: 0x01 green, 0x02 blue, 0x04 purple
            uint32_t qualityBit = 0;
            if (itemStats->m_quality == game::ITEM_QUALITY_UNCOMMON) {
                qualityBit = 0x01;
            } else if (itemStats->m_quality == game::ITEM_QUALITY_RARE) {
                qualityBit = 0x02;
            } else if (itemStats->m_quality == game::ITEM_QUALITY_EPIC) {
                qualityBit = 0x04;
            }
            return (qualityBitmask & qualityBit) != 0;
        });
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
