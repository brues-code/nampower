//
// Created by pmacc on 2/15/2026.
//

#include "player_scripts.hpp"
#include "auras.hpp"
#include "helper.hpp"
#include "items.hpp"
#include "offsets.hpp"
#include "logging.hpp"
#include "registration.hpp"
#include <string>

namespace Nampower {
    static uint32_t GetPlayerMovementFlags() {
        return game::UnitGetMovementFlags(game::GetActivePlayerUnit());
    }

    uint32_t __fastcall Script_PlayerIsMoving(uintptr_t *luaState) {
        auto movementFlags = GetPlayerMovementFlags();
        constexpr uint32_t MOVEFLAG_MASK_MOVING =
            game::MOVEFLAG_FORWARD | game::MOVEFLAG_BACKWARD |
            game::MOVEFLAG_STRAFE_LEFT | game::MOVEFLAG_STRAFE_RIGHT |
            game::MOVEFLAG_PITCH_UP | game::MOVEFLAG_PITCH_DOWN |
            game::MOVEFLAG_JUMPING | game::MOVEFLAG_FALLINGFAR |
            game::MOVEFLAG_SPLINE_ELEVATION;

        PushLuaBool(luaState, movementFlags & MOVEFLAG_MASK_MOVING);
        return 1;
    }

    uint32_t __fastcall Script_PlayerIsRooted(uintptr_t *luaState) {
        auto movementFlags = GetPlayerMovementFlags();
        PushLuaBool(luaState, movementFlags & game::MOVEFLAG_ROOT);
        return 1;
    }

    uint32_t __fastcall Script_PlayerIsSwimming(uintptr_t *luaState) {
        auto movementFlags = GetPlayerMovementFlags();
        PushLuaBool(luaState, movementFlags & game::MOVEFLAG_SWIMMING);
        return 1;
    }

    uint32_t __fastcall Script_LearnTalentRank(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) || !lua_isnumber(luaState, 2) || !lua_isnumber(luaState, 3)) {
            luaL_error(luaState, "Usage: LearnTalentRank(talentPage, talentIndex, rank)");
            return 0;
        }

        constexpr uint32_t CMSG_LEARN_TALENT = 0x0251;

        auto talentPage = LuaToInt32(luaState, 1);
        auto talentIndex = LuaToInt32(luaState, 2);
        auto requestedRank = LuaToInt32(luaState, 3);

        if (talentPage < 1 || talentPage > 3) {
            luaL_error(luaState, "LearnTalentRank: talentPage must be in range 1-3");
            return 0;
        }
        if (talentIndex < 1 || talentIndex > 32) {
            luaL_error(luaState, "LearnTalentRank: talentIndex must be in range 1-32");
            return 0;
        }
        if (requestedRank < 1 || requestedRank > 5) {
            luaL_error(luaState, "LearnTalentRank: rank must be in range 1-5");
            return 0;
        }

        if (!game::GetActivePlayerUnit()) {
            luaL_error(luaState, "LearnTalentRank: active player not available");
            return 0;
        }

        // The player's talent tabs, which EnterWorldUI builds (BuildTalentTabs 0x4f2c00): an array of pointers to
        // 16-byte records, each with its talent count at +8 and its first Talent.dbc row (0x54 bytes, the talent
        // id first) at +0xC
        struct TalentTab {
            uint32_t id;
            uint32_t pointsSpent;
            uint32_t talentCount;
            const uint8_t *talents;
        };
        auto const tabCount = *reinterpret_cast<const uint32_t *>(Offsets::TalentTabCount);
        auto const tabs = *reinterpret_cast<TalentTab *const *const *>(Offsets::TalentTabs);
        auto const tab = static_cast<uint32_t>(talentPage) <= tabCount ? tabs[talentPage - 1] : nullptr;
        if (!tab || static_cast<uint32_t>(talentIndex) > tab->talentCount) {
            luaL_error(luaState, "LearnTalentRank: talent page/index out of bounds");
            return 0;
        }
        auto const talentId = *reinterpret_cast<const uint32_t *>(tab->talents + (talentIndex - 1) * 0x54);

        CDataStore dataStore;
        dataStore.Put(CMSG_LEARN_TALENT);
        dataStore.Put(talentId);
        dataStore.Put(static_cast<uint32_t>(requestedRank - 1));
        dataStore.Send();

        lua_pushnumber(luaState, 1);
        return 1;
    }

    uint32_t __fastcall Script_DisenchantAll(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1) && !lua_isstring(luaState, 1)) {
            luaL_error(luaState, "Usage: DisenchantAll(itemIdOrName, [includeSoulbound]) or DisenchantAll(quality, [includeSoulbound])\n"
                "quality: \"greens\", \"blues\", \"purples\", or combinations like \"greens|blues\" or \"greens|blues|purples\"\n"
                "itemIdOrName: item ID (number) or item name (string)\n"
                "includeSoulbound: optional number - pass 1 to include soulbound items (defaults to 0)");
            return 0;
        }

        using KnowsSpellT = bool (__thiscall *)(uintptr_t *unit, uint32_t spellId);
        auto const playerUnit = game::GetActivePlayerUnit();
        if (!playerUnit ||
            !reinterpret_cast<KnowsSpellT>(Offsets::CGUnit_C_KnowsSpell)(playerUnit, DISENCHANT_SPELL_ID)) {
            luaL_error(luaState, "You do not have the Disenchant spell");
            return 0;
        }

        ResetDisenchantState();

        if (lua_isnumber(luaState, 1)) {
            gDisenchantItemId = LuaToUInt32(luaState, 1);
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
                    lua_pushnil(luaState);
                    return 1;
                }
                gDisenchantItemId = game::GetItemId(itemSearchResult.item);
            }
        }

        gDisenchantIncludeSoulbound = LuaFlagArg(luaState, 2);

        bool success = TryDisenchant();

        PushLuaBool(luaState, success);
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
            luaL_error(luaState, "Usage: GetPlayerAuraDuration(auraSlot)");
            return 0;
        }

        auto auraSlot = LuaToUInt32(luaState, 1);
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
            luaL_error(luaState, "Usage: CancelPlayerAuraSlot(auraSlot)");
            return 0;
        }

        auto auraSlot = LuaToUInt32(luaState, 1);
        if (auraSlot >= kMaxCancelAuraSlots) {
            lua_pushnil(luaState);
            return 1;
        }

        auto *unitFields = game::GetActivePlayerUnitFields();
        if (!unitFields) {
            lua_pushnil(luaState);
            return 1;
        }

        auto spellId = static_cast<int>(unitFields->aura[auraSlot]);
        if (spellId == 0) {
            lua_pushnil(luaState);
            return 1;
        }

        auto const cancelAura = reinterpret_cast<void(__fastcall *)(int)>(Offsets::Spell_C_CancelAura);
        cancelAura(spellId);

        lua_pushnumber(luaState, 1);
        return 1;
    }

    uint32_t __fastcall Script_CancelPlayerAuraSpellId(uintptr_t *luaState) {
        if (!lua_isnumber(luaState, 1)) {
            luaL_error(luaState, "Usage: CancelPlayerAuraSpellId(spellId, [ignoreMissing])");
            return 0;
        }

        auto spellId = LuaToUInt32(luaState, 1);
        if (spellId == 0) {
            lua_pushnil(luaState);
            return 1;
        }

        auto const ignoreMissing = LuaFlagArg(luaState, 2);

        if (!ignoreMissing) {
            auto *unitFields = game::GetActivePlayerUnitFields();
            if (!unitFields) {
                lua_pushnil(luaState);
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
                lua_pushnil(luaState);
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
