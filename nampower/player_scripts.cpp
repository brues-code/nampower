//
// Created by pmacc on 2/15/2026.
//

#include "player_scripts.hpp"
#include "auras.hpp"
#include "helper.hpp"
#include "items.hpp"
#include "offsets.hpp"
#include "registration.hpp"
#include <string>

namespace Nampower {
    static uint32_t GetPlayerMovementFlags() {
        auto const unit = game::GetActivePlayerUnit();
        if (!unit) return 0;

        // Movement flags are at offset 0x9E8 from unit base (divide by 4 for uintptr_t* indexing)
        return *(unit + 0x27A);
    }

    uint32_t __fastcall Script_PlayerIsMoving(uintptr_t *luaState) {
        auto movementFlags = GetPlayerMovementFlags();
        constexpr uint32_t MOVEFLAG_MASK_MOVING =
            game::MOVEFLAG_FORWARD | game::MOVEFLAG_BACKWARD |
            game::MOVEFLAG_STRAFE_LEFT | game::MOVEFLAG_STRAFE_RIGHT |
            game::MOVEFLAG_PITCH_UP | game::MOVEFLAG_PITCH_DOWN |
            game::MOVEFLAG_JUMPING | game::MOVEFLAG_FALLINGFAR |
            game::MOVEFLAG_SPLINE_ELEVATION;

        if (movementFlags & MOVEFLAG_MASK_MOVING) {
            lua_pushnumber(luaState, 1);
        } else {
            lua_pushnil(luaState);
        }
        return 1;
    }

    uint32_t __fastcall Script_PlayerIsRooted(uintptr_t *luaState) {
        auto movementFlags = GetPlayerMovementFlags();
        if (movementFlags & game::MOVEFLAG_ROOT) {
            lua_pushnumber(luaState, 1);
        } else {
            lua_pushnil(luaState);
        }
        return 1;
    }

    uint32_t __fastcall Script_PlayerIsSwimming(uintptr_t *luaState) {
        auto movementFlags = GetPlayerMovementFlags();
        if (movementFlags & game::MOVEFLAG_SWIMMING) {
            lua_pushnumber(luaState, 1);
        } else {
            lua_pushnil(luaState);
        }
        return 1;
    }

    uint32_t __fastcall Script_LearnTalentRank(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) || !lua_isnumber(luaState, 2) || !lua_isnumber(luaState, 3)) {
            lua_error(luaState, "Usage: LearnTalentRank(talentPage, talentIndex, rank)");
            return 0;
        }

        constexpr uintptr_t CGTalentInfo_m_talentTabs = 0x00BDCD24;
        constexpr uintptr_t CGTalentInfo_m_talents = 0x00BDCD28;
        constexpr uint32_t CMSG_LEARN_TALENT = 0x0251;

        auto talentPage = static_cast<int32_t>(lua_tonumber(luaState, 1));
        auto talentIndex = static_cast<int32_t>(lua_tonumber(luaState, 2));
        auto requestedRank = static_cast<int32_t>(lua_tonumber(luaState, 3));

        if (talentPage < 1 || talentPage > 3) {
            lua_error(luaState, "LearnTalentRank: talentPage must be in range 1-3");
            return 0;
        }
        if (talentIndex < 1 || talentIndex > 32) {
            lua_error(luaState, "LearnTalentRank: talentIndex must be in range 1-32");
            return 0;
        }
        if (requestedRank < 1 || requestedRank > 5) {
            lua_error(luaState, "LearnTalentRank: rank must be in range 1-5");
            return 0;
        }

        auto const playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto *playerUnit = game::ClntObjMgrObjectPtr(game::TYPEMASK_PLAYER, playerGuid);
        if (!playerUnit) {
            lua_error(luaState, "LearnTalentRank: active player not available");
            return 0;
        }

        auto talentPage0Index = talentPage - 1;
        auto talentIndex0 = talentIndex - 1;
        int32_t talentTabCount = 0;
        if (!SafeRead(reinterpret_cast<void *>(CGTalentInfo_m_talentTabs), talentTabCount)) {
            lua_error(luaState, "LearnTalentRank: unable to read talent tab count");
            return 0;
        }

        if (talentPage0Index < 0 || talentPage0Index >= talentTabCount || talentIndex0 < 0) {
            lua_error(luaState, "LearnTalentRank: talent page/index out of bounds");
            return 0;
        }

        uintptr_t talentsBase = 0;
        if (!SafeRead(reinterpret_cast<void *>(CGTalentInfo_m_talents), talentsBase)) {
            lua_error(luaState, "LearnTalentRank: unable to read talents base pointer");
            return 0;
        }

        if (talentsBase == 0) {
            lua_error(luaState, "LearnTalentRank: talents base pointer is null");
            return 0;
        }

        auto talentTabSlotAddr = talentsBase + static_cast<uintptr_t>(talentPage0Index) * sizeof(uint32_t);
        uintptr_t talentTabPtr = 0;
        if (!SafeRead(reinterpret_cast<void *>(talentTabSlotAddr), talentTabPtr)) {
            lua_error(luaState, "LearnTalentRank: unable to read talent tab pointer");
            return 0;
        }

        if (talentTabPtr == 0) {
            lua_error(luaState, "LearnTalentRank: talent tab pointer is null");
            return 0;
        }

        uint32_t talentCountInTab = 0;
        uintptr_t talentListBase = 0;
        if (!SafeRead(reinterpret_cast<void *>(talentTabPtr + 0x8), talentCountInTab) ||
            !SafeRead(reinterpret_cast<void *>(talentTabPtr + 0xC), talentListBase)) {
            lua_error(luaState, "LearnTalentRank: unable to read talent tab metadata");
            return 0;
        }

        if (talentCountInTab == 0 || talentCountInTab >= 512 || talentListBase == 0) {
            lua_error(luaState, "LearnTalentRank: invalid talent tab metadata");
            return 0;
        }

        if (talentIndex0 >= static_cast<int32_t>(talentCountInTab)) {
            lua_error(luaState, "LearnTalentRank: talent index not present in selected tab");
            return 0;
        }

        auto talentEntryPtr = talentListBase + static_cast<uintptr_t>(talentIndex0) * 0x54;
        int32_t talentId = 0;
        if (!SafeRead(reinterpret_cast<void *>(talentEntryPtr), talentId)) {
            lua_error(luaState, "LearnTalentRank: unable to read talent entry");
            return 0;
        }
        if (talentId <= 0 || talentId >= 200000) {
            lua_error(luaState, "LearnTalentRank: resolved invalid talentId");
            return 0;
        }

        auto requestedRank0Index = requestedRank - 1;
        CDataStore dataStore;
        dataStore.Put(CMSG_LEARN_TALENT);
        dataStore.Put(static_cast<uint32_t>(talentId));
        dataStore.Put(static_cast<uint32_t>(requestedRank0Index));
        dataStore.Send();

        lua_pushnumber(luaState, 1);
        return 1;
    }

    uint32_t __fastcall Script_DisenchantAll(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) && !lua_isstring(luaState, 1)) {
            lua_error(luaState, "Usage: DisenchantAll(itemIdOrName, [includeSoulbound]) or DisenchantAll(quality, [includeSoulbound])\n"
                "quality: \"greens\", \"blues\", \"purples\", or combinations like \"greens|blues\" or \"greens|blues|purples\"\n"
                "itemIdOrName: item ID (number) or item name (string)\n"
                "includeSoulbound: optional number - pass 1 to include soulbound items (defaults to 0)");
            return 0;
        }

        using KnowsSpellT = bool (__thiscall *)(uintptr_t *unit, uint32_t spellId);
        auto const playerUnit = game::GetActivePlayerUnit();
        if (!playerUnit ||
            !reinterpret_cast<KnowsSpellT>(Offsets::CGUnit_C_KnowsSpell)(playerUnit, DISENCHANT_SPELL_ID)) {
            lua_error(luaState, "You do not have the Disenchant spell");
            return 0;
        }

        ResetDisenchantState();

        if (lua_isnumber(luaState, 1)) {
            gDisenchantItemId = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        } else if (lua_isstring(luaState, 1)) {
            const char *param = lua_tostring(luaState, 1);

            bool isQualityString = false;
            uint32_t qualityBitmask = 0;

            std::string paramStr(param);
            size_t start = 0;
            size_t end = 0;

            while (end != std::string::npos) {
                end = paramStr.find('|', start);
                std::string token = paramStr.substr(start, (end == std::string::npos) ? std::string::npos : end - start);

                if (_stricmp(token.c_str(), "greens") == 0) {
                    qualityBitmask |= DISENCHANT_QUALITY_GREEN;
                    isQualityString = true;
                } else if (_stricmp(token.c_str(), "blues") == 0) {
                    qualityBitmask |= DISENCHANT_QUALITY_BLUE;
                    isQualityString = true;
                } else if (_stricmp(token.c_str(), "purples") == 0) {
                    qualityBitmask |= DISENCHANT_QUALITY_PURPLE;
                    isQualityString = true;
                }

                start = (end == std::string::npos) ? std::string::npos : end + 1;
            }

            if (isQualityString) {
                gDisenchantQuality = qualityBitmask;
            } else {
                auto itemSearchResult = FindPlayerItem(0, param);
                if (!itemSearchResult.found()) {
                    lua_pushnumber(luaState, 0);
                    return 1;
                }
                gDisenchantItemId = game::GetItemId(itemSearchResult.item);
            }
        }

        if (lua_isnumber(luaState, 2)) {
            gDisenchantIncludeSoulbound = (lua_tonumber(luaState, 2) != 0);
        }

        bool success = TryDisenchant();

        lua_pushnumber(luaState, success ? 1 : 0);
        return 1;
    }

    // shows text in chat as a system line, as the client shows its own notices (the ready check's, for one)
    static void AddSystemChatLine(const char *text) {
        using AddChatLineT = void (__fastcall *)(const char *text, game::CHAT_COMMAND_ID type, const char *sender,
                                                 uint32_t language, const char *channel, const char *name2,
                                                 const char *tag, uint64_t bubbleGuid, uint32_t rank,
                                                 uint64_t reportGuid);
        reinterpret_cast<AddChatLineT>(Offsets::AddChatLine)(text, game::CHAT_CMD_SYSTEM, nullptr, 0, nullptr, nullptr,
                                                             nullptr, 0, 0, 0);
    }

    bool TryDisenchant() {
        DEBUG_LOG("Trying disenchant with quality filter " << gDisenchantQuality << " itemId " << gDisenchantItemId);
        if (gDisenchantQuality == 0 && gDisenchantItemId == 0) {
            ResetDisenchantState();
            return false;
        }

        auto const itemSearchResult = FindPlayerDisenchantItem(gDisenchantItemId, gDisenchantQuality,
                                                               gDisenchantIncludeSoulbound);

        if (!itemSearchResult.found()) {
            DEBUG_LOG("No disenchantable item found, stopping disenchant");
            AddSystemChatLine("No more items to disenchant.");
            ResetDisenchantState();
            return false;
        }

        auto item = itemSearchResult.item;
        if (!item || !item->object.m_obj) {
            DEBUG_LOG("Invalid item, stopping disenchant");
            ResetDisenchantState();
            return false;
        }
        uint64_t itemGuid = item->object.m_obj->m_guid;

        auto const playerUnit = game::GetActivePlayerUnit();
        if (!playerUnit) {
            DEBUG_LOG("No player unit, stopping disenchant");
            ResetDisenchantState();
            return false;
        }

        using ItemObjectLinkT = const char *(__thiscall *)(game::CGItem_C *item);
        if (auto const itemLink = reinterpret_cast<ItemObjectLinkT>(Offsets::ItemObjectLink)(item)) {
            std::string message = "Disenchanting ";
            message += itemLink;
            message += " move during cast to cancel.";
            AddSystemChatLine(message.c_str());
        }

        auto currentTime = GetTime();
        gNextDisenchantTimeMs = currentTime + 5000;

        auto const castSpell = reinterpret_cast<Spell_C_CastSpellT>(Offsets::Spell_C_CastSpell);
        bool success = castSpell(playerUnit, DISENCHANT_SPELL_ID, nullptr, itemGuid);

        if (!success) {
            DEBUG_LOG("Cast failed, stopping disenchant");
            AddSystemChatLine("Disenchant interrupted or failed.");
            ResetDisenchantState();
            return false;
        }

        return true;
    }

    uint32_t __fastcall Script_GetPlayerAuraDuration(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: GetPlayerAuraDuration(auraSlot)");
            return 0;
        }

        auto auraSlot = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        if (auraSlot >= MAX_AURA_SLOTS) {
            lua_pushnil(luaState);
            return 1;
        }

        auto *unitFields = game::GetActivePlayerUnitFields();
        if (!unitFields) {
            lua_pushnil(luaState);
            return 1;
        }
        uint32_t spellId = unitFields->aura[auraSlot];

        uint32_t expirationTime = AuraExpiryTimes()[auraSlot];
        int remainingDurationMs = static_cast<int>(RemainingMs(expirationTime, GetTime()));

        lua_pushnumber(luaState, spellId);
        lua_pushnumber(luaState, remainingDurationMs);
        lua_pushnumber(luaState, expirationTime);
        return 3;
    }

    // the player's positive aura slots, the ones a player can cancel
    constexpr uint32_t kMaxCancelAuraSlots = 32;

    uint32_t __fastcall Script_CancelPlayerAuraSlot(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: CancelPlayerAuraSlot(auraSlot)");
            return 0;
        }

        auto auraSlot = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        if (auraSlot >= kMaxCancelAuraSlots) {
            lua_pushnumber(luaState, 0);
            return 1;
        }

        auto *unitFields = game::GetActivePlayerUnitFields();
        if (!unitFields) {
            lua_pushnumber(luaState, 0);
            return 1;
        }

        auto spellId = static_cast<int>(unitFields->aura[auraSlot]);
        if (spellId == 0) {
            lua_pushnumber(luaState, 0);
            return 1;
        }

        auto const cancelAura = reinterpret_cast<void(__fastcall *)(int)>(Offsets::Spell_C_CancelAura);
        cancelAura(spellId);

        lua_pushnumber(luaState, 1);
        return 1;
    }

    uint32_t __fastcall Script_CancelPlayerAuraSpellId(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            lua_error(luaState, "Usage: CancelPlayerAuraSpellId(spellId, [ignoreMissing])");
            return 0;
        }

        auto spellId = static_cast<uint32_t>(lua_tonumber(luaState, 1));
        if (spellId == 0) {
            lua_pushnumber(luaState, 0);
            return 1;
        }

        bool ignoreMissing = false;
        if (lua_isnumber(luaState, 2)) {
            ignoreMissing = (static_cast<int>(lua_tonumber(luaState, 2)) == 1);
        }

        if (!ignoreMissing) {
            auto *unitFields = game::GetActivePlayerUnitFields();
            if (!unitFields) {
                lua_pushnumber(luaState, 0);
                return 1;
            }

            bool foundSpell = false;
            for (uint32_t auraSlot = 0; auraSlot < kMaxCancelAuraSlots; ++auraSlot) {
                if (unitFields->aura[auraSlot] == spellId) {
                    foundSpell = true;
                    break;
                }
            }

            if (!foundSpell) {
                lua_pushnumber(luaState, 0);
                return 1;
            }
        }

        auto const cancelAura = reinterpret_cast<void(__fastcall *)(uint32_t)>(Offsets::Spell_C_CancelAura);
        cancelAura(spellId);

        lua_pushnumber(luaState, 1);
        return 1;
    }

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"DisenchantAll", &Script_DisenchantAll},
        {"GetPlayerAuraDuration", &Script_GetPlayerAuraDuration},
        {"CancelPlayerAuraSlot", &Script_CancelPlayerAuraSlot},
        {"CancelPlayerAuraSpellId", &Script_CancelPlayerAuraSpellId},
        {"LearnTalentRank", &Script_LearnTalentRank},
        {"PlayerIsMoving", &Script_PlayerIsMoving},
        {"PlayerIsRooted", &Script_PlayerIsRooted},
        {"PlayerIsSwimming", &Script_PlayerIsSwimming},
    };
}
