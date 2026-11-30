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


namespace Nampower {
    using GetContainerGuidT = uint64_t (__fastcall *)(int32_t bagIndex);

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

    static std::string ToLowerCase(const char *str) {
        std::string result;
        if (!str) return result;

        while (*str) {
            result += static_cast<char>(tolower(*str));
            ++str;
        }
        return result;
    }

    static uint32_t GetItemIdFromCache(const char *itemName) {
        if (!itemName) return 0;

        std::string lowerName = ToLowerCase(itemName);
        auto it = itemNameToIdCache.find(lowerName);
        if (it != itemNameToIdCache.end()) {
            return it->second;
        }
        return 0;
    }

    static void CacheItemNameToId(const char *itemName, uint32_t itemId) {
        if (!itemName || itemId == 0) return;

        std::string lowerName = ToLowerCase(itemName);
        itemNameToIdCache[lowerName] = itemId;
    }

    void ResolveCachedItemName(uint32_t &searchItemId, const char *&searchItemName) {
        if (searchItemId == 0 && searchItemName) {
            if (auto const cachedItemId = GetItemIdFromCache(searchItemName)) {
                searchItemId = cachedItemId;
                searchItemName = nullptr;
            }
        }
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

    static uintptr_t *GetBagPtrFromContainer(uintptr_t *containerPtr) {
        auto vftable = game::GetObjectVFTable(containerPtr);
        using GetBagPtrT = uintptr_t * (__thiscall *)(uintptr_t *);
        auto getBagPtrFunc = reinterpret_cast<GetBagPtrT>(vftable[4]);
        return getBagPtrFunc(containerPtr);
    }

    uintptr_t *GetPlayerInventory() {
        auto const playerUnit = game::GetActivePlayerUnit();
        return playerUnit ? game::GetPlayerInventoryPtr(playerUnit) : nullptr;
    }

    game::CGItem_C *GetInventoryItem(uint32_t inventorySlot) {
        auto const inventory = GetPlayerInventory();
        if (!inventory) {
            return nullptr;
        }
        return reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot)(inventory, inventorySlot);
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

    namespace {
        using ItemMatch = std::function<bool(game::CGItem_C *)>;

        // returns nonzero to stop the walk at item
        using WalkInventoryCallbackT = int (__fastcall *)(game::CGItem_C *item, void *context);
        // returns the item it stopped at, with the GUID of the list that holds it (the player's, or a bag's) and its
        // slot in that list, or nullptr with both zeroed
        using WalkInventoryT = game::CGItem_C *(__thiscall *)(uintptr_t *inventory, WalkInventoryCallbackT callback,
                                                             void *context, uint64_t *ownerGuid, uint32_t *slot,
                                                             uint32_t mask);

        int __fastcall MatchItem(game::CGItem_C *item, void *context) {
            return (*static_cast<const ItemMatch *>(context))(item) ? 1 : 0;
        }

        // the bag and slot of a slot of the player's own inventory list
        void SetPlayerListSlot(PlayerItemSearchResult &result, uint32_t inventorySlot) {
            if (inventorySlot >= InventoryFirstSlot(KEYRING_BAG_INDEX)) {
                result.bagIndex = KEYRING_BAG_INDEX;
            } else if (inventorySlot >= InventoryFirstSlot(BANK_BAG_INDEX) && inventorySlot < 63) {
                result.bagIndex = BANK_BAG_INDEX;
            } else if (inventorySlot >= InventoryFirstSlot(0) && inventorySlot < InventoryFirstSlot(BANK_BAG_INDEX)) {
                result.bagIndex = 0;
            } else {
                // the equipment, and the bags themselves in 19-22 and 63-68
                result.bagIndex = EQUIPPED_BAG_INDEX;
            }
            result.slot = inventorySlot - InventoryFirstSlot(result.bagIndex);
        }
    }

    PlayerItemSearchResult FindInventoryItem(uint32_t mask, const ItemMatch &match) {
        PlayerItemSearchResult result;
        auto const inventory = GetPlayerInventory();
        if (!inventory) {
            return result;
        }

        uint64_t ownerGuid = 0;
        uint32_t slot = 0;
        result.item = reinterpret_cast<WalkInventoryT>(Offsets::WalkInventory)(
            inventory, &MatchItem, const_cast<ItemMatch *>(&match), &ownerGuid, &slot, mask);
        if (!result.item) {
            return result;
        }

        if (ownerGuid == game::ClntObjMgrGetActivePlayerGuid()) {
            SetPlayerListSlot(result, slot);
            return result;
        }

        // the contents of one of the bags 1-10, the client's containers 0-9
        auto const getContainerGuid = reinterpret_cast<GetContainerGuidT>(Offsets::GetContainerGuid);
        for (int32_t bagIndex = 1; bagIndex <= 10; ++bagIndex) {
            if (getContainerGuid(bagIndex - 1) == ownerGuid) {
                result.bagIndex = bagIndex;
                break;
            }
        }
        result.slot = slot;
        return result;
    }

    PlayerItemSearchResult FindPlayerItem(uint32_t searchItemId, const char *searchItemName) {
        ResolveCachedItemName(searchItemId, searchItemName);
        return FindInventoryItem(INVENTORY_CARRIED, [&](game::CGItem_C *item) {
            return DoesItemMatch(game::GetItemId(item), searchItemId, searchItemName);
        });
    }

    bool GetItemIdOrNameFromLuaParam(uintptr_t *luaState, int paramIndex, uint32_t &itemId, const char *&itemName) {
        itemId = 0;
        itemName = nullptr;
        if (lua_isnumber(luaState, paramIndex)) {
            itemId = LuaToUInt32(luaState, paramIndex);
            return true;
        }
        if (lua_isstring(luaState, paramIndex)) {
            itemName = lua_tostring(luaState, paramIndex);
            return true;
        }
        return false;
    }

    game::CGItem_C *FindEquippedTrinket(uint32_t itemIdOrSlot, const char *itemName) {
        constexpr uint32_t kTopTrinketSlot = 12;
        constexpr uint32_t kBottomTrinketSlot = 13;

        if (!itemName) {
            if (itemIdOrSlot == 1 || itemIdOrSlot == 13) {
                return GetInventoryItem(kTopTrinketSlot);
            }
            if (itemIdOrSlot == 2 || itemIdOrSlot == 14) {
                return GetInventoryItem(kBottomTrinketSlot);
            }
        }

        ResolveCachedItemName(itemIdOrSlot, itemName);
        for (auto const slot: {kTopTrinketSlot, kBottomTrinketSlot}) {
            auto const item = GetInventoryItem(slot);
            if (item && DoesItemMatch(game::GetItemId(item), itemIdOrSlot, itemName)) {
                return item;
            }
        }
        return nullptr;
    }

    // the bags and the backpack only: neither equipped items nor the bank
    PlayerItemSearchResult FindPlayerDisenchantItem(uint32_t itemId, uint32_t qualityBitmask, bool includeSoulbound) {
        auto const isBound = reinterpret_cast<CGItem_C_IsBoundT>(Offsets::CGItem_C_IsBound);

        return FindInventoryItem(INVENTORY_BAG_SLOTS | INVENTORY_BACKPACK, [&](game::CGItem_C *item) {
            auto const currentItemId = game::GetItemId(item);
            if (itemId != 0 && currentItemId != itemId) {
                return false;
            }

            auto const *itemStats = GetItemStats(currentItemId);
            if (!itemStats) {
                return false;
            }

            // Always skip quest items (check by class or startQuestID)
            if (itemStats->m_class == game::ITEM_CLASS_QUEST || itemStats->m_startQuestID > 0) {
                return false;
            }

            if (!includeSoulbound && isBound(item)) {
                return false;
            }

            if (itemId != 0) {
                return true;
            }

            if (itemStats->m_class != game::ITEM_CLASS_WEAPON && itemStats->m_class != game::ITEM_CLASS_ARMOR) {
                return false;
            }

            uint32_t qualityBit = 0;
            if (itemStats->m_quality == game::ITEM_QUALITY_UNCOMMON) {
                qualityBit = DISENCHANT_QUALITY_GREEN;
            } else if (itemStats->m_quality == game::ITEM_QUALITY_RARE) {
                qualityBit = DISENCHANT_QUALITY_BLUE;
            } else if (itemStats->m_quality == game::ITEM_QUALITY_EPIC) {
                qualityBit = DISENCHANT_QUALITY_PURPLE;
            }
            return (qualityBitmask & qualityBit) != 0;
        });
    }

    std::string GetItemIconPath(uint32_t displayId) {
        using ClientDBStringLookupT = const char *(__fastcall *)(uint32_t index);
        using GetInventoryArtT = const char *(__fastcall *)(uint32_t displayId);
        constexpr uint32_t kIconDirectoryString = 3;

        auto const directory = reinterpret_cast<ClientDBStringLookupT>(Offsets::ClientDBStringLookup)(
            kIconDirectoryString);
        auto const iconName = reinterpret_cast<GetInventoryArtT>(Offsets::CGItem_C_GetInventoryArt)(displayId);

        std::string path = directory ? directory : "";
        if (!path.empty()) {
            path += '\\';
        }
        path += iconName ? iconName : "";
        return path;
    }

    // Callback function for DBCache
    void __fastcall ItemStatsCallback(uint32_t itemId, const uint64_t *ownerGuid, void *userData, bool resultFlag) {
        if (resultFlag) {
            uint64_t guid = 0;
            auto itemStats = getRow(itemCache, itemId, &guid, &ItemStatsCallback, nullptr, false);
            if (itemStats) {
                itemStatsCache[itemId] = reinterpret_cast<game::ItemStats_C *>(itemStats);
            }
        }
    }

    // The item's stats from the cache, else from the client's item cache. An item the client has not cached
    // yet is asked of the server, and ItemStatsCallback caches it when it arrives.
    game::ItemStats_C *GetItemStats(uint32_t itemId) {
        auto const it = itemStatsCache.find(itemId);
        if (it != itemStatsCache.end()) {
            return it->second;
        }

        // the owner a miss puts in the item query; the client's own callers send 0 (CGItem_C::Use 0x5D8D47)
        uint64_t guid = 0;
        auto const itemStats = reinterpret_cast<game::ItemStats_C *>(
            getRow(itemCache, itemId, &guid, &ItemStatsCallback, nullptr, true));
        if (itemStats) {
            itemStatsCache[itemId] = itemStats;
        }
        return itemStats;
    }
}
