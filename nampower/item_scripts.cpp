#include "main.hpp"

#include "dbc_fields.hpp"
#include "helper.hpp"
#include "items.hpp"
#include "logging.hpp"
#include "lua_refs.hpp"
#include "offsets.hpp"
#include "registration.hpp"

#include <string>
#include <array>
#include <cstring>

namespace Nampower {
    // Reusable table references to reduce memory allocations
    static int basicItemInfoTableRef = LUA_REFNIL;
    static int itemInfoTableRef = LUA_REFNIL;
    static int equippedItemsTableRef = LUA_REFNIL;
    static int targetEquippedItemsTableRef = LUA_REFNIL;
    static int bagItemsTableRef = LUA_REFNIL;
    static int trinketsTableRef = LUA_REFNIL;
    static uint32_t lastTrinketCount = 0;
    static int itemStatsTableRef = LUA_REFNIL;

    // Maps to store separate references for each array field name (for Field functions)
    static std::unordered_map<std::string, int> itemStatsArrayFieldRefs;

    // Maps to store separate references for nested array fields (for main table functions)
    static std::unordered_map<std::string, int> itemStatsNestedArrayRefs;

    // Bag items table references (11 bags: 0-10, plus special indices for -1 bank, -2 keyring)
    static std::array<int, MAX_BAGS> bagTableRefs{};

    // Item entry table references: 2D matrix [bagIndex][slot] for direct mapping
    static std::array<std::array<int, MAX_BAG_SLOTS>, MAX_BAGS> itemEntryTableRefs{};

    // Equipped item table references for player (slots 0-18)
    static std::array<int, MAX_EQUIPPED_SLOTS> equippedItemTableRefs{};

    // Equipped item table references for non-player (target) inspections (slots 0-18)
    static std::array<int, MAX_EQUIPPED_SLOTS> targetEquippedItemTableRefs{};

    // Trinket-specific table references (separate from equippedItemTableRefs/itemEntryTableRefs)
    static std::array<int, MAX_EQUIPPED_SLOTS> equippedTrinketTableRefs{};
    static std::array<std::array<int, MAX_BAG_SLOTS>, MAX_BAGS> bagTrinketTableRefs{};

    // String keys used when pushing item data to Lua

    uint32_t __fastcall Script_GetItemIconTexture(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetItemIconTexture(displayInfoId)");
            return 0;
        }

        uint32_t displayInfoId = static_cast<uint32_t>(lua_tonumber(luaState, 1));

        auto const getInventoryArt = reinterpret_cast<GetInventoryArtT>(Offsets::CGItem_C_GetInventoryArt);
        char *texturePath = getInventoryArt(displayInfoId);

        if (texturePath && texturePath[0] != '\0' && !strstr(texturePath, "QuestionMark")) {
            lua_pushstring(luaState, texturePath);
        } else {
            lua_pushnil(luaState);
        }

        return 1;
    }

    int32_t NormalizeSpellChargeValue(int32_t chargeValue) {
        return chargeValue < 0 ? -chargeValue : chargeValue;
    }

    int32_t GetMaxSpellChargesRemaining(const int32_t *spellChargesRemaining) {
        int32_t maxChargesRemaining = 0;
        for (int i = 0; i < 5; ++i) {
            int32_t normalizedValue = NormalizeSpellChargeValue(spellChargesRemaining[i]);
            if (normalizedValue > maxChargesRemaining) {
                maxChargesRemaining = normalizedValue;
            }
        }
        return maxChargesRemaining;
    }

    // Sets the table on top of the stack to what another player's or a target's equipped item shows
    void SetBasicItemFields(uintptr_t *luaState, const game::CGItem *cgItem) {
        PushTableValue(luaState, "itemId", cgItem->itemId);
        PushTableValue(luaState, "permanentEnchantId", cgItem->permanentEnchantId);
        PushTableValue(luaState, "tempEnchantId", cgItem->tempEnchantId);
        PushTableValue(luaState, "randomPropertiesId", cgItem->randomPropertiesId);
    }

    void CreateBasicItemInfoTable(uintptr_t *luaState, game::CGItem *cgItem) {
        if (!cgItem) {
            lua_pushnil(luaState);
            return;
        }

        GetTableRef(luaState, basicItemInfoTableRef);
        SetBasicItemFields(luaState, cgItem);
    }

    // The values the item tables show of one of the player's items, which has its fields
    CachedItemData ReadItemData(game::CGItem_C *item) {
        auto const itemFields = item->itemFields;

        CachedItemData data;
        data.itemId = game::GetItemId(item);
        data.stackCount = itemFields->stackCount;
        data.duration = itemFields->duration;
        data.spellChargesRemaining = GetMaxSpellChargesRemaining(itemFields->spellChargesRemaining);
        data.flags = itemFields->flags;
        data.randomPropertiesId = itemFields->randomPropertiesId;
        data.permanentEnchantId = itemFields->permEnchantmentSlot.id;
        data.tempEnchantId = itemFields->tempEnchantmentSlot.id;
        data.tempEnchantmentTimeLeftMs = itemFields->tempEnchantmentSlot.duration;
        data.tempEnchantmentCharges = itemFields->tempEnchantmentSlot.charges;
        data.durability = itemFields->durability;
        data.maxDurability = itemFields->maxDurability;
        return data;
    }

    // Sets the table on top of the stack to the item's values
    void SetItemDataFields(uintptr_t *luaState, const CachedItemData &data) {
        PushTableValue(luaState, "itemId", data.itemId);
        PushTableValue(luaState, "stackCount", data.stackCount);
        PushTableValue(luaState, "duration", data.duration);
        PushTableValue(luaState, "spellChargesRemaining", data.spellChargesRemaining);
        PushTableValue(luaState, "flags", data.flags);
        PushTableValue(luaState, "randomPropertiesId", data.randomPropertiesId);
        PushTableValue(luaState, "permanentEnchantId", data.permanentEnchantId);
        PushTableValue(luaState, "tempEnchantId", data.tempEnchantId);
        PushTableValue(luaState, "tempEnchantmentTimeLeftMs", data.tempEnchantmentTimeLeftMs);
        PushTableValue(luaState, "tempEnchantmentCharges", data.tempEnchantmentCharges);
        PushTableValue(luaState, "durability", data.durability);
        PushTableValue(luaState, "maxDurability", data.maxDurability);
    }

    void CreateItemInfoTable(uintptr_t *luaState, game::CGItem_C *item) {
        if (!item || !item->itemFields) {
            lua_pushnil(luaState);
            return;
        }

        GetTableRef(luaState, itemInfoTableRef);
        SetItemDataFields(luaState, ReadItemData(item));
    }

    // slot counts from 0 within the bag and is below MAX_BAG_SLOTS
    void ClearBagSlot(uintptr_t *luaState, int32_t bagIndex, uint32_t slot) {
        auto &cachedData = bagItemDataCache[BagCacheIndex(bagIndex)][slot];
        if (cachedData.itemId != 0) {
            cachedData = CachedItemData();

            lua_pushnumber(luaState, static_cast<double>(slot + 1));
            lua_pushnil(luaState);
            lua_settable(luaState, -3);
        }
    }

    // Updates the entry of the bag's table on top of the stack for item, which is at slot (from 0 within the bag,
    // and within the bag's cache) of bagIndex, or of the equipped slots for EQUIPPED_BAG_INDEX.
    void PushBagCGItemToTable(uintptr_t *luaState, int32_t bagIndex, uint32_t slot, game::CGItem_C *item) {
        if (!item->itemFields) {
            DEBUG_LOG("missing itemfields at slot " << slot << " itemId " << game::GetItemId(item));
            return;
        }

        auto const currentData = ReadItemData(item);

        auto const equipped = bagIndex == EQUIPPED_BAG_INDEX;
        auto &cachedData = equipped ? equippedItemDataCache[slot] : bagItemDataCache[BagCacheIndex(bagIndex)][slot];

        // the table already holds this item as it is
        if (!(currentData != cachedData)) {
            return;
        }

        lua_pushnumber(luaState, static_cast<double>(slot + 1)); // lua is 1 indexed
        GetTableRef(luaState, equipped ? equippedItemTableRefs[slot] : itemEntryTableRefs[BagCacheIndex(bagIndex)][slot]);
        SetItemDataFields(luaState, currentData);
        lua_settable(luaState, -3);

        cachedData = currentData;
    }

    using CGItem_C_UseT = uint32_t (__thiscall *)(game::CGItem_C *item, uint64_t *targetGuid, int useBindConfirm);

    // The unit an item is used on: the unit token or GUID string given second, else the current target, else
    // the player. A second argument that names no unit raises a Lua error.
    uint64_t GetItemUseTarget(uintptr_t *luaState, const char *usage) {
        if (lua_gettop(luaState) < 2) {
            auto const targetGuid = game::GetCurrentTargetGuid();
            return targetGuid != 0 ? targetGuid : game::ClntObjMgrGetActivePlayerGuid();
        }

        if (!lua_isnumber(luaState, 2) && !lua_isstring(luaState, 2)) {
            lua_error(luaState, usage);
            return 0;
        }
        auto const targetGuid = GetUnitGuidFromLuaParam(luaState, 2);
        if (targetGuid == 0) {
            lua_error(luaState, "Unable to determine target guid");
        }
        return targetGuid;
    }

    uint32_t __fastcall Script_FindPlayerItemSlot(uintptr_t *luaState) {
        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);

        if (!playerUnit) {
            lua_error(luaState, "Unable to get player unit");
            return 0;
        }

        uint32_t searchItemId = 0;
        const char *searchItemName = nullptr;

        if (lua_isnumber(luaState, 1)) {
            searchItemId = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        } else if (lua_isstring(luaState, 1)) {
            searchItemName = lua_tostring(luaState, 1);
        } else {
            lua_error(luaState, "Usage: FindPlayerItemSlot(itemName) or FindPlayerItemSlot(itemId)");
            return 0;
        }

        auto result = FindPlayerItem(searchItemId, searchItemName);
        if (!result.found()) {
            lua_pushnil(luaState);
            lua_pushnil(luaState);
            return 2;
        }

        if (result.bagIndex == EQUIPPED_BAG_INDEX) {
            lua_pushnil(luaState);
        } else {
            lua_pushnumber(luaState, static_cast<double>(result.bagIndex));
        }
        lua_pushnumber(luaState, static_cast<double>(result.slot + 1)); // lua is 1 indexed
        return 2;
    }

    uint32_t __fastcall Script_UseItemIdOrName(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) && !lua_isstring(luaState, 1)) {
            lua_error(luaState, "Usage: UseItemIdOrName(itemIdOrName, [target])");
            return 0;
        }

        uint32_t searchItemId = 0;
        const char *searchItemName = nullptr;

        if (lua_isnumber(luaState, 1)) {
            searchItemId = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        } else {
            searchItemName = lua_tostring(luaState, 1);
        }

        auto targetGuid = GetItemUseTarget(luaState, "Usage: UseItemIdOrName(itemIdOrName, [target])");

        auto itemSearchResult = FindPlayerItem(searchItemId, searchItemName);
        if (!itemSearchResult.found()) {
            lua_pushnumber(luaState, 0);
            return 1;
        }

        auto const useItem = reinterpret_cast<CGItem_C_UseT>(Offsets::CGItem_C_Use);

        auto const result = useItem(itemSearchResult.item, &targetGuid, 0);
        lua_pushnumber(luaState, result);
        return 1;
    }

    uint32_t __fastcall Script_UseTrinket(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) && !lua_isstring(luaState, 1)) {
            lua_error(luaState, "Usage: UseTrinket(slot|itemIdOrName, [target])");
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

        auto targetGuid = GetItemUseTarget(luaState, "Usage: UseTrinket(slot|itemIdOrName, [target])");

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
            ResolveCachedItemName(searchItemId, searchItemName);
            for (uint32_t slot : {12u, 13u}) {
                auto candidate = getBagItem(inventory, slot);
                if (candidate && DoesItemMatch(game::GetItemId(candidate), searchItemId, searchItemName)) {
                    item = candidate;
                    break;
                }
            }
        }

        if (!item) {
            lua_pushnumber(luaState, -1);
            return 1;
        }

        auto const useItem = reinterpret_cast<CGItem_C_UseT>(Offsets::CGItem_C_Use);

        auto const result = useItem(item, &targetGuid, 0);
        lua_pushnumber(luaState, result);
        return 1;
    }

    uint32_t __fastcall Script_GetTrinkets(uintptr_t *luaState) {
        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
        auto const getInventoryArt = reinterpret_cast<GetInventoryArtT>(Offsets::CGItem_C_GetInventoryArt);

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);

        bool copyTable = false;
        if (lua_isnumber(luaState, 1)) {
            copyTable = static_cast<int>(lua_tonumber(luaState, 1)) != 0;
        }

        if (copyTable) {
            lua_newtable(luaState);
        } else {
            GetTableRef(luaState, trinketsTableRef);
        }

        if (!playerUnit) {
            return 1;
        }

        auto inventory = game::GetPlayerInventoryPtr(playerUnit);
        uint32_t luaIndex = 1;

        auto pushTrinket = [&](int32_t bagIndex, uint32_t slot, game::CGItem_C *item) {
            auto itemId = item ? game::GetItemId(item) : 0;

            if (bagIndex != EQUIPPED_BAG_INDEX && slot >= MAX_BAG_SLOTS) {
                return;
            }
            auto const luaSlot = slot + 1;
            auto const equipped = bagIndex == EQUIPPED_BAG_INDEX;
            auto &cachedData = equipped ? equippedTrinketDataCache[slot] : bagTrinketDataCache[bagIndex][slot];

            auto const itemStats = item ? GetItemStats(itemId) : nullptr;
            auto const isTrinket = itemStats && itemStats->m_inventoryType == game::INVTYPE_TRINKET;

            // Build current trinket data for comparison
            CachedTrinketData currentData;
            currentData.itemId = isTrinket ? itemId : 0;

            auto const hasChanged = copyTable || currentData != cachedData;

            // Always push trinkets to maintain sequential indices
            if (isTrinket) {
                lua_pushnumber(luaState, static_cast<double>(luaIndex));

                if (copyTable) {
                    lua_newtable(luaState);
                } else {
                    // Use dedicated trinket table refs, separate from GetEquippedItems/GetBagItems refs
                    GetTableRef(luaState, equipped ? equippedTrinketTableRefs[slot] : bagTrinketTableRefs[bagIndex][slot]);
                }

                // Only update trinket details if data changed
                if (hasChanged) {
                    PushTableValue(luaState, "itemId", itemId);
                    if (bagIndex == EQUIPPED_BAG_INDEX) {
                        lua_pushstring(luaState, "bagIndex");
                        lua_pushnil(luaState);
                        lua_settable(luaState, -3);
                    } else {
                        PushTableValue(luaState, "bagIndex", bagIndex);
                    }
                    PushTableValue(luaState, "slotIndex", luaSlot);
                    const char *trinketName = itemStats->m_displayName[0] ? itemStats->m_displayName[0] : "Unknown";
                    PushTableValue(luaState, "trinketName", trinketName);
                    PushTableValue(luaState, "itemLevel", itemStats->m_itemLevel);

                    // Get texture path using display ID
                    if (itemStats->m_displayInfoID > 0) {
                        char *texturePath = getInventoryArt(itemStats->m_displayInfoID);
                        if (texturePath && texturePath[0] != '\0') {
                            PushTableValue(luaState, "texture", texturePath);
                        } else {
                            PushTableValue(luaState, "texture", reinterpret_cast<const char *>(Offsets::InvQuestionMark));
                        }
                    } else {
                        PushTableValue(luaState, "texture", reinterpret_cast<const char *>(Offsets::InvQuestionMark));
                    }
                }

                lua_settable(luaState, -3);

                luaIndex++;
            }

            if (!copyTable) {
                cachedData = currentData;
            }
        };

        // Equipped trinket slots (0-based slots 12 and 13)
        for (uint32_t slot : {12u, 13u}) {
            auto item = getBagItem(inventory, slot);
            pushTrinket(EQUIPPED_BAG_INDEX, slot, item);
        }

        // the backpack and bags 1-4
        for (int32_t bagIndex = 0; bagIndex <= 4; ++bagIndex) {
            VisitBagSlots(bagIndex, [&](game::CGItem_C *item, uint32_t slot) {
                pushTrinket(bagIndex, slot, item);
                return false;
            });
        }

        // Clear any stale entries from the Lua table (when trinkets are removed)
        if (!copyTable) {
            uint32_t currentTrinketCount = luaIndex - 1;
            for (uint32_t i = currentTrinketCount; i < lastTrinketCount; ++i) {
                lua_pushnumber(luaState, static_cast<double>(i + 1));
                lua_pushnil(luaState);
                lua_settable(luaState, -3);
            }
            lastTrinketCount = currentTrinketCount;
        }

        return 1;
    }

    uint32_t __fastcall Script_GetEquippedItems(uintptr_t *luaState) {
        uint64_t guid;

        if (lua_gettop(luaState) >= 1) {
            guid = GetUnitGuidFromLuaParam(luaState, 1);
            if (guid == 0) {
                lua_error(luaState, "Usage: GetEquippedItems() or GetEquippedItems(unitStr) or GetEquippedItems(guid)");
                return 0;
            }
        } else {
            guid = game::ClntObjMgrGetActivePlayerGuid();
        }

        auto unit = game::GetObjectPtr(guid);

        if (!unit) {
            lua_error(luaState, "Unable to get unit");
            return 0;
        }

        auto const canInspectUnit = reinterpret_cast<CanInspectUnitT>(Offsets::CanInspectUnit);
        if (!canInspectUnit(unit)) {
            lua_error(luaState, "Cannot inspect unit");
            return 0;
        }

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        bool isPlayer = (guid == playerGuid);

        // Use separate outer tables for player vs target to avoid cross-contamination
        GetTableRef(luaState, isPlayer ? equippedItemsTableRef : targetEquippedItemsTableRef);


        if (isPlayer) {
            auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
            auto inventory = game::GetPlayerInventoryPtr(unit);

            for (uint32_t slot = 0; slot < MAX_EQUIPPED_SLOTS; slot++) {
                auto item = getBagItem(inventory, slot);
                if (item) {
                    PushBagCGItemToTable(luaState, EQUIPPED_BAG_INDEX, slot, item);
                } else {
                    // so the next item in the slot is pushed even when it matches the last one
                    equippedItemDataCache[slot] = CachedItemData();
                    lua_pushnumber(luaState, static_cast<double>(slot + 1));
                    lua_pushnil(luaState);
                    lua_settable(luaState, -3);
                }
            }
        } else {
            auto const getEquippedItem = reinterpret_cast<CGUnit_C_GetEquippedItemAtSlotT>(
                Offsets::CGUnit_C_GetEquippedItemAtSlot);

            for (uint32_t slot = 0; slot < MAX_EQUIPPED_SLOTS; slot++) {
                auto cgItem = getEquippedItem(unit, slot);
                lua_pushnumber(luaState, static_cast<double>(slot+1)); // lua is 1 indexed
                if (cgItem) {
                    GetTableRef(luaState, targetEquippedItemTableRefs[slot]);
                    SetBasicItemFields(luaState, cgItem);
                } else {
                    lua_pushnil(luaState);
                }
                lua_settable(luaState, -3);
            }
        }

        return 1;
    }

    uint32_t __fastcall Script_GetEquippedItem(uintptr_t *luaState) {
        if (lua_gettop(luaState) < 2) {
            lua_error(luaState, "Usage: GetEquippedItem(unitStr, slot) or GetEquippedItem(guid, slot)");
            return 0;
        }

        uint64_t guid;
        if (lua_gettop(luaState) >= 1) {
            guid = GetUnitGuidFromLuaParam(luaState, 1);
            if (guid == 0) {
                lua_error(luaState, "Usage: GetEquippedItem(unitStr, slot) or GetEquippedItem(guid, slot)");
                return 0;
            }
        } else {
            guid = game::ClntObjMgrGetActivePlayerGuid();
        }

        if (!lua_isnumber(luaState, 2)) {
            lua_error(luaState, "Slot must be a number between 1 and 19");
            return 0;
        }

        auto luaSlot = static_cast<uint32_t>(lua_tonumber(luaState, 2));

        if (luaSlot < 1 || luaSlot > 19) {
            lua_error(luaState, "Slot must be between 1 and 19");
            return 0;
        }

        auto unit = game::GetObjectPtr(guid);
        if (!unit) {
            lua_error(luaState, "Unable to get unit");
            return 0;
        }

        auto const canInspectUnit = reinterpret_cast<CanInspectUnitT>(Offsets::CanInspectUnit);
        if (!canInspectUnit(unit)) {
            lua_error(luaState, "Cannot inspect unit");
            return 0;
        }

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        bool isPlayer = (guid == playerGuid);

        if (isPlayer) {
            auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);
            auto inventory = game::GetPlayerInventoryPtr(unit);

            auto item = getBagItem(inventory, luaSlot-1); // luaSlot is 1-indexed
            CreateItemInfoTable(luaState, item);
        } else {
            auto const getEquippedItem = reinterpret_cast<CGUnit_C_GetEquippedItemAtSlotT>(
                Offsets::CGUnit_C_GetEquippedItemAtSlot);

            auto cgItem = getEquippedItem(unit, luaSlot - 1); // luaSlot is 1-indexed
            CreateBasicItemInfoTable(luaState, cgItem);
        }

        return 1;
    }

    uint32_t __fastcall Script_GetBagItem(uintptr_t *luaState) {
        if (lua_gettop(luaState) < 2) {
            lua_error(luaState, "Usage: GetBagItem(bagIndex, slot)");
            return 0;
        }

        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Bag index must be a number");
            return 0;
        }
        auto bagIndex = static_cast<int32_t>(lua_tonumber(luaState, 1));

        if (!lua_isnumber(luaState, 2)) {
            lua_error(luaState, "Slot must be a number");
            return 0;
        }
        auto luaSlot = static_cast<uint32_t>(lua_tonumber(luaState, 2));

        // the backpack, bank and keyring are ranges of the player's inventory slots
        auto const slot = InventoryFirstSlot(bagIndex) + luaSlot - 1;

        auto const getBagItem = reinterpret_cast<CGBag_C_GetItemAtSlotT>(Offsets::CGBag_C_GetItemAtSlot);

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto player = game::GetObjectPtr(playerGuid);
        if (!player) {
            lua_pushnil(luaState);
            return 1;
        }
        auto inventory = game::GetPlayerInventoryPtr(player);

        game::CGItem_C *item = nullptr;

        if (bagIndex == 0) {
            if (slot < 23 || slot > 38) {
                lua_error(luaState, "Slot must be between 1 and 16 for bag 0 (backpack)");
                return 0;
            }
            item = getBagItem(inventory, slot);
        } else if (bagIndex >= 1 && bagIndex <= 10) {
            if (bagIndex >= 5 && !BankIsOpen()) {
                lua_error(luaState, "Bank is not open");
                return 0;
            }

            auto const bagPtr = GetEquippedBag(bagIndex);
            if (!bagPtr) {
                lua_pushnil(luaState);
                return 1;
            }

            if (slot >= *bagPtr) {
                lua_error(luaState, "Slot exceeds bag size");
                return 0;
            }

            item = getBagItem(bagPtr, slot);
        } else if (bagIndex == -1) {
            if (!BankIsOpen() && slot >= 39 && slot <= 62) {
                lua_error(luaState, "Bank is not open");
                return 0;
            }

            if ((slot >= 39 && slot <= 62) || (slot >= 69 && slot <= 80)) {
                item = getBagItem(inventory, slot);
            } else {
                lua_error(luaState, "For bag -1, slot must be 1-24 (bank) or 31-42 (buyback) (Lua 1-indexed)");
                return 0;
            }
        } else if (bagIndex == -2) {
            if (slot < 81 || slot > 96) {
                lua_error(luaState, "For bag -2 (keyring), slot must be 1-16 (Lua 1-indexed)");
                return 0;
            }
            item = getBagItem(inventory, slot);
        } else {
            lua_error(luaState, "Invalid bag index. Valid values: 0, 1-4, -1, 5-10 (bank), -2 (keyring)");
            return 0;
        }

        CreateItemInfoTable(luaState, item);
        return 1;
    }

    // Updates the bag's reusable table from its slots and pushes it, or pushes nothing and returns 0 for a bank
    // bag while the bank is closed or before the player object exists. A bag slot without a bag clears its table.
    uint32_t GetSingleBagItems(uintptr_t *luaState, int32_t bagIndex) {
        if (bagIndex != BANK_BAG_INDEX && bagIndex != KEYRING_BAG_INDEX && (bagIndex < 0 || bagIndex > 10)) {
            lua_error(luaState,
                      "Invalid bag index. Valid values: 0 (backpack), 1-4, -1 (bank backpack), 5-10 (bank), -2 (keyring)");
            return 0;
        }

        auto const isBank = bagIndex == BANK_BAG_INDEX || bagIndex >= 5;
        if ((isBank && !BankIsOpen()) || !GetPlayerInventory()) {
            return 0;
        }

        GetTableRef(luaState, bagTableRefs[BagCacheIndex(bagIndex)]);

        uint32_t bagSize = 0;
        VisitBagSlots(bagIndex, [&](game::CGItem_C *item, uint32_t slot) {
            if (slot >= MAX_BAG_SLOTS) {
                return true;
            }
            if (item) {
                PushBagCGItemToTable(luaState, bagIndex, slot, item);
            } else {
                ClearBagSlot(luaState, bagIndex, slot);
            }
            bagSize = slot + 1;
            return false;
        });

        // the slots past the bag's end: all of them for an empty bag slot, and those of a bigger bag it replaced
        for (auto slot = bagSize; slot < MAX_BAG_SLOTS; slot++) {
            ClearBagSlot(luaState, bagIndex, slot);
        }
        return 1;
    }

    uint32_t GetAllBagItems(uintptr_t* luaState) {
        // Get or create reusable main table
        GetTableRef(luaState, bagItemsTableRef);

        // the bank's entries go while it is closed, so a closed bank does not show the last contents
        for (int32_t bagIndex: {0, 1, 2, 3, 4, KEYRING_BAG_INDEX, BANK_BAG_INDEX, 5, 6, 7, 8, 9, 10}) {
            auto const top = lua_gettop(luaState);
            lua_pushnumber(luaState, static_cast<double>(bagIndex));
            if (!GetSingleBagItems(luaState, bagIndex)) {
                lua_pushnil(luaState);
            }
            lua_settable(luaState, -3);
            lua_settop(luaState, top);
        }

        return 1;
    }

    uint32_t __fastcall Script_GetBagItems(uintptr_t *luaState) {
        if (lua_gettop(luaState) == 1) {
            if (!lua_isnumber(luaState, 1)) {
                lua_error(luaState, "Bag index must be a number");
                return 0;
            }

            const auto bagIndex = static_cast<int32_t>(lua_tonumber(luaState, 1));
            return GetSingleBagItems(luaState, bagIndex);
        }

        return GetAllBagItems(luaState);
    }

    uint32_t __fastcall Script_GetItemLevel(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetItemLevel(itemId)");
            return 0;
        }

        // an item the client has not cached yet is requested from the server
        auto const itemStats = GetItemStats(static_cast<uint32_t>(lua_tonumber(luaState, 1)));
        if (!itemStats) {
            lua_error(luaState, "Item not found in DBCache");
            return 0;
        }

        lua_pushnumber(luaState, itemStats->m_itemLevel);
        return 1;
    }

    uint32_t __fastcall Script_GetItemStats(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetItemStats(itemId, [copy])");
            return 0;
        }

        uint32_t itemId = static_cast<uint32_t>(lua_tonumber(luaState, 1));

        // Check for optional copy parameter
        bool useCopy = false;
        if (lua_isnumber(luaState, 2)) {
            useCopy = static_cast<int>(lua_tonumber(luaState, 2)) != 0;
        }

        // Get from cache
        game::ItemStats_C *item = GetItemStats(itemId);
        if (!item) {
            lua_pushnil(luaState);
            return 1;
        }

        // Create new table or get reusable table based on copy parameter
        if (useCopy) {
            lua_newtable(luaState);
        } else {
            GetTableRef(luaState, itemStatsTableRef);
        }

        PushAllFields(luaState, item, itemStatsFieldSet, useCopy ? nullptr : &itemStatsNestedArrayRefs);

        return 1; // Return the table
    }

    uint32_t __fastcall Script_GetItemStatsField(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) || !lua_isstring(luaState, 2)) {
            lua_error(luaState, "Usage: GetItemStatsField(itemId, fieldName, [copy])");
            return 0;
        }

        uint32_t itemId = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        const char *fieldName = lua_tostring(luaState, 2);

        // Check for optional copy parameter
        bool useCopy = false;
        if (lua_isnumber(luaState, 3)) {
            useCopy = static_cast<int>(lua_tonumber(luaState, 3)) != 0;
        }

        // Get from cache
        game::ItemStats_C *item = GetItemStats(itemId);
        if (!item) {
            lua_pushnil(luaState);
            return 1;
        }

        if (PushFieldByName(luaState, item, itemStatsFieldSet, fieldName, useCopy ? nullptr : &itemStatsArrayFieldRefs)) {
            return 1;
        }

        lua_error(luaState, "Unknown field name");
        return 0;
    }

    uint32_t __fastcall Script_GetAmmo(uintptr_t *luaState) {
        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);

        if (!playerUnit) {
            lua_pushnil(luaState);
            return 1;
        }

        auto playerFields = game::GetPlayerFields(playerUnit);
        if (!playerFields) {
            lua_pushnil(luaState);
            return 1;
        }

        // Get PLAYER_AMMO_ID at byte offset 0x102c from player fields
        auto ammoId = *reinterpret_cast<uint32_t *>(playerFields + 0x102c);
        if (ammoId == 0) {
            lua_pushnil(luaState);
            return 1;
        }

        // the stacks in the backpack and bags 1-4
        uint32_t totalCount = 0;
        for (int32_t bagIndex = 0; bagIndex <= 4; ++bagIndex) {
            VisitBagSlots(bagIndex, [&](game::CGItem_C *item, uint32_t) {
                if (item && item->itemFields && game::GetItemId(item) == ammoId) {
                    totalCount += item->itemFields->stackCount;
                }
                return false;
            });
        }

        lua_pushnumber(luaState, static_cast<double>(ammoId));
        lua_pushnumber(luaState, static_cast<double>(totalCount));
        return 2;
    }

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"GetItemLevel", &Script_GetItemLevel},
        {"GetItemStats", &Script_GetItemStats},
        {"GetItemStatsField", &Script_GetItemStatsField},
        {"FindPlayerItemSlot", &Script_FindPlayerItemSlot},
        {"GetEquippedItems", &Script_GetEquippedItems},
        {"GetEquippedItem", &Script_GetEquippedItem},
        {"GetBagItems", &Script_GetBagItems},
        {"GetBagItem", &Script_GetBagItem},
        {"UseItemIdOrName", &Script_UseItemIdOrName},
        {"UseTrinket", &Script_UseTrinket},
        {"GetTrinkets", &Script_GetTrinkets},
        {"GetItemIconTexture", &Script_GetItemIconTexture},
        {"GetAmmo", &Script_GetAmmo},
    };
}
