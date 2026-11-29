//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "main.hpp"
#include "offsets.hpp"

#include <array>
#include <initializer_list>

namespace Nampower {
    using TooltipItemStatsCallbackT = void (__fastcall *)(uint32_t itemId, const uint64_t *ownerGuid, void *userData, bool resultFlag);

    using DBCache_ItemCacheDBGetRowT = uint32_t * (__thiscall  *)(void *this_ptr, uint32_t itemId, uint64_t *guid, TooltipItemStatsCallbackT callback, uintptr_t *userData, bool requestIfMissing);

    using GetInventoryArtT = char * (__fastcall *)(uint32_t displayId);
    using CGItem_C_ItemIsQuestOrSoulboundT = uint32_t (__fastcall *)(game::CGItem_C *item);

    constexpr int32_t EQUIPPED_BAG_INDEX = -3;
    constexpr int32_t BANK_BAG_INDEX = -1;
    constexpr int32_t KEYRING_BAG_INDEX = -2;

    // Cache constants
    constexpr uint32_t MAX_BAGS = 13;  // 0-10 for regular bags, 11 for -1 (bank), 12 for -2 (keyring)
    constexpr uint32_t BANK_CACHE_INDEX = 11;
    constexpr uint32_t KEYRING_CACHE_INDEX = 12;
    constexpr uint32_t MAX_BAG_SLOTS = 64;  // Increased to 64 for future-proofing
    constexpr uint32_t MAX_EQUIPPED_SLOTS = 19;

    struct PlayerItemSearchResult {
        game::CGItem_C *item = nullptr;
        int32_t bagIndex = 0;   // -3 equipped, -1 bank main slots, -2 keyring, 0 backpack, 1-9 bag indices
        uint32_t slot = 0;

        bool found() const { return item != nullptr; }
    };

    // Cached item data for change detection
    struct CachedItemData {
        uint32_t itemId;
        uint32_t stackCount;
        uint32_t duration;
        int32_t spellChargesRemaining;
        uint32_t flags;
        uint32_t randomPropertiesId;
        uint32_t permanentEnchantId;
        uint32_t tempEnchantId;
        uint32_t tempEnchantmentTimeLeftMs;
        uint32_t tempEnchantmentCharges;
        uint32_t durability;
        uint32_t maxDurability;

        CachedItemData() : itemId(0), stackCount(0), duration(0), spellChargesRemaining(0), flags(0),
                           randomPropertiesId(0),
                           permanentEnchantId(0), tempEnchantId(0),
                           tempEnchantmentTimeLeftMs(0), tempEnchantmentCharges(0),
                           durability(0), maxDurability(0) {}

        bool operator==(const CachedItemData& other) const {
            return itemId == other.itemId &&
                   stackCount == other.stackCount &&
                   duration == other.duration &&
                   spellChargesRemaining == other.spellChargesRemaining &&
                   flags == other.flags &&
                   randomPropertiesId == other.randomPropertiesId &&
                   permanentEnchantId == other.permanentEnchantId &&
                   tempEnchantId == other.tempEnchantId &&
                   tempEnchantmentTimeLeftMs == other.tempEnchantmentTimeLeftMs &&
                   tempEnchantmentCharges == other.tempEnchantmentCharges &&
                   durability == other.durability &&
                   maxDurability == other.maxDurability;
        }

        bool operator!=(const CachedItemData& other) const {
            return !(*this == other);
        }
    };

    // Cached trinket data for change detection (2D matrix by [bagIndex][slot])
    struct CachedTrinketData {
        uint32_t itemId;

        CachedTrinketData() : itemId(0) {}

        bool operator==(const CachedTrinketData& other) const {
            return itemId == other.itemId;
        }

        bool operator!=(const CachedTrinketData& other) const {
            return !(*this == other);
        }
    };

    // Cache arrays (defined in items.cpp)
    extern std::array<std::array<CachedItemData, MAX_BAG_SLOTS>, MAX_BAGS> bagItemDataCache;
    extern std::array<CachedItemData, MAX_EQUIPPED_SLOTS> equippedItemDataCache;
    extern std::array<std::array<CachedTrinketData, MAX_BAG_SLOTS>, MAX_BAGS> bagTrinketDataCache;
    extern std::array<CachedTrinketData, MAX_EQUIPPED_SLOTS> equippedTrinketDataCache;

    uintptr_t *GetBagPtrFromContainer(uintptr_t *containerPtr);

    // The player's inventory, which holds the equipped items, backpack, bank and keyring slots, or nullptr
    uintptr_t *GetPlayerInventory();

    // The bag in an equipped bag slot (1-4) or bank bag slot (5-10), or nullptr when the slot is empty
    uintptr_t *GetEquippedBag(int32_t bagIndex);

    bool BankIsOpen();

    // Calls visit(item, slot) for every slot of one of the player's bags, with a null item for an empty slot,
    // until visit returns true. bagIndex numbers the bags as PlayerItemSearchResult does, and slot is what the
    // client's bag functions take: -3 equipped (inventory slots 0-18), 0 backpack (23-38), 1-4 bags and 5-10 bank
    // bags (from 0), -1 bank (inventory slots 39-62), -2 keyring (81-96). Returns true when visit stopped the walk.
    template<typename Visit>
    bool VisitBagSlots(int32_t bagIndex, Visit visit) {
        uintptr_t *bag = nullptr;
        uint32_t first = 0;
        uint32_t end = 0;

        if (bagIndex >= 1 && bagIndex <= 10) {
            bag = GetEquippedBag(bagIndex);
            end = bag ? *bag : 0;
        } else {
            bag = GetPlayerInventory();
            switch (bagIndex) {
                case EQUIPPED_BAG_INDEX: first = 0; end = 19; break;
                case 0: first = 23; end = 39; break;
                case BANK_BAG_INDEX: first = 39; end = 63; break;
                case KEYRING_BAG_INDEX: first = 81; end = 97; break;
                default: return false;
            }
        }

        if (!bag) {
            return false;
        }

        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
        for (uint32_t slot = first; slot < end; ++slot) {
            if (visit(getBagItem(bag, slot), slot)) {
                return true;
            }
        }
        return false;
    }

    // The first item in the bags, searched in order, that match accepts
    template<typename Match>
    PlayerItemSearchResult FindItemInBags(std::initializer_list<int32_t> bagIndexes, Match match) {
        PlayerItemSearchResult result;
        for (auto const bagIndex: bagIndexes) {
            auto const found = VisitBagSlots(bagIndex, [&](game::CGItem_C *item, uint32_t slot) {
                if (!item || !match(item)) {
                    return false;
                }
                result.item = item;
                result.bagIndex = bagIndex;
                result.slot = slot;
                return true;
            });
            if (found) {
                break;
            }
        }
        return result;
    }

    void ClearItemCaches();
    game::ItemStats_C* GetItemStats(uint32_t itemId);
    uint32_t GetItemIdFromCache(const char *itemName);
    void CacheItemNameToId(const char *itemName, uint32_t itemId);
    bool DoesItemMatch(uint32_t itemId, uint32_t searchItemId, const char *searchItemName);
    PlayerItemSearchResult FindPlayerItem(uint32_t searchItemId, const char *searchItemName);
    PlayerItemSearchResult FindPlayerDisenchantItem(uint32_t qualityBitmask, bool includeSoulbound = false);

}
