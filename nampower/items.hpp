//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "main.hpp"
#include "offsets.hpp"

#include <array>
#include <functional>

namespace Nampower {
    using CGBag_C_GetItemAtSlotT = game::CGItem_C * (__thiscall *)(uintptr_t *bag, uint32_t slot);

    using TooltipItemStatsCallbackT = void (__fastcall *)(uint32_t itemId, const uint64_t *ownerGuid, void *userData, bool resultFlag);

    using DBCache_ItemCacheDBGetRowT = uint32_t * (__thiscall  *)(void *this_ptr, uint32_t itemId, uint64_t *guid, TooltipItemStatsCallbackT callback, uintptr_t *userData, bool requestIfMissing);

    using CGItem_C_IsBoundT = bool (__fastcall *)(game::CGItem_C *item);

    constexpr int32_t EQUIPPED_BAG_INDEX = -3;
    constexpr int32_t BANK_BAG_INDEX = -1;
    constexpr int32_t KEYRING_BAG_INDEX = -2;

    // Cache constants
    constexpr uint32_t MAX_BAGS = 13;  // 0-10 for regular bags, 11 for -1 (bank), 12 for -2 (keyring)
    constexpr uint32_t BANK_CACHE_INDEX = 11;
    constexpr uint32_t KEYRING_CACHE_INDEX = 12;
    constexpr uint32_t MAX_BAG_SLOTS = 64;
    constexpr uint32_t MAX_EQUIPPED_SLOTS = 19;

    // The player inventory slot that holds slot 0 of the backpack (23), the bank (39) or the keyring (81). The
    // equipped slots start the inventory, and bags 1-10 number their own slots, so both start at 0.
    constexpr uint32_t InventoryFirstSlot(int32_t bagIndex) {
        return bagIndex == 0                   ? 23u
               : bagIndex == BANK_BAG_INDEX    ? 39u
               : bagIndex == KEYRING_BAG_INDEX ? 81u
                                               : 0u;
    }

    // The index of a bag in the per-bag caches: bags 0-10 as they are, the bank and the keyring after them.
    constexpr uint32_t BagCacheIndex(int32_t bagIndex) {
        return bagIndex == BANK_BAG_INDEX      ? BANK_CACHE_INDEX
               : bagIndex == KEYRING_BAG_INDEX ? KEYRING_CACHE_INDEX
                                               : static_cast<uint32_t>(bagIndex);
    }

    // The slots WalkInventory (0x622420) searches. With none of the first four bits it searches the carried items:
    // the equipment, the bags and their contents, the backpack and the keyring, never the bank.
    constexpr uint32_t INVENTORY_CARRIED = 0;
    constexpr uint32_t INVENTORY_BAG_SLOTS = 0x2;   // slots 19-22, the bags and their contents
    constexpr uint32_t INVENTORY_BACKPACK = 0x4;    // slots 23-38

    struct PlayerItemSearchResult {
        game::CGItem_C *item = nullptr;
        // -3 equipped (slots 19-22 for the bags themselves), -1 bank, -2 keyring, 0 backpack, 1-10 bags
        int32_t bagIndex = 0;
        uint32_t slot = 0;      // from 0 within the bag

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


    // The player's inventory, which holds the equipped items, backpack, bank and keyring slots, or nullptr
    uintptr_t *GetPlayerInventory();

    // The item in one of the player's inventory slots (0-18 equipped, 23-38 backpack and so on), or nullptr
    game::CGItem_C *GetInventoryItem(uint32_t inventorySlot);

    // The bag in an equipped bag slot (1-4) or bank bag slot (5-10), or nullptr when the slot is empty
    uintptr_t *GetEquippedBag(int32_t bagIndex);

    bool BankIsOpen();

    // Calls visit(item, slot) for every slot of one of the player's bags, with a null item for an empty slot,
    // until visit returns true. bagIndex numbers the bags as PlayerItemSearchResult does, and slot counts from 0
    // within the bag: -3 equipped (19 slots), 0 backpack (16), 1-4 bags and 5-10 bank bags (their size), -1 bank
    // (24), -2 keyring (32, slots 81-112 as the client walks them). Returns true when visit stopped the walk.
    template<typename Visit>
    bool VisitBagSlots(int32_t bagIndex, Visit visit) {
        uintptr_t *bag = nullptr;
        uint32_t size = 0;

        if (bagIndex >= 1 && bagIndex <= 10) {
            bag = GetEquippedBag(bagIndex);
            size = bag ? *bag : 0;
        } else {
            bag = GetPlayerInventory();
            switch (bagIndex) {
                case EQUIPPED_BAG_INDEX: size = MAX_EQUIPPED_SLOTS; break;
                case 0: size = 16; break;
                case BANK_BAG_INDEX: size = 24; break;
                case KEYRING_BAG_INDEX: size = 32; break;
                default: return false;
            }
        }

        if (!bag) {
            return false;
        }

        // the backpack, bank and keyring are ranges of the player's inventory slots
        auto const first = InventoryFirstSlot(bagIndex);
        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
        for (uint32_t slot = 0; slot < size; ++slot) {
            if (visit(getBagItem(bag, first + slot), slot)) {
                return true;
            }
        }
        return false;
    }

    // The first of the player's items in the slots of mask that match accepts, searched as the client searches its
    // inventory (WalkInventory 0x622420): slot by slot, a bag's contents after the bag, skipping broken items
    PlayerItemSearchResult FindInventoryItem(uint32_t mask, const std::function<bool(game::CGItem_C *)> &match);

    void ClearItemCaches();
    game::ItemStats_C* GetItemStats(uint32_t itemId);
    // Turns a search by name into a search by id once a search has matched the name to an item
    void ResolveCachedItemName(uint32_t &searchItemId, const char *&searchItemName);
    bool DoesItemMatch(uint32_t itemId, uint32_t searchItemId, const char *searchItemName);
    // the first carried item (INVENTORY_CARRIED) with the id, or else the name
    PlayerItemSearchResult FindPlayerItem(uint32_t searchItemId, const char *searchItemName);
    // Reads an item id (a number) or name (a string) at a Lua argument; false for any other argument
    bool GetItemIdOrNameFromLuaParam(uintptr_t *luaState, int paramIndex, uint32_t &itemId, const char *&itemName);
    // The equipped trinket an argument names: 1 or 13 the top slot, 2 or 14 the bottom, another id or a name the
    // trinket in either slot that has it; nullptr for none
    game::CGItem_C *FindEquippedTrinket(uint32_t itemIdOrSlot, const char *itemName);
    // The next item in the bags to disenchant: the item id when one is given, else a weapon or armor piece of a quality
    // in the bitmask. Quest items are always skipped, and bound items unless includeSoulbound is set.
    PlayerItemSearchResult FindPlayerDisenchantItem(uint32_t itemId, uint32_t qualityBitmask, bool includeSoulbound);
    // The icon texture path of an item display as GetItemInfo builds it: the icon directory, a backslash and the
    // display's icon name, which is INV_Misc_QuestionMark for a display with none
    std::string GetItemIconPath(uint32_t displayId);

}
