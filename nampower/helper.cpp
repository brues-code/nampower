//
// Created by pmacc on 9/21/2024.
//

#include "helper.hpp"
#include "offsets.hpp"
#include "main.hpp"
#include "dbc_fields.hpp"
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <string>

namespace Nampower {
    std::unordered_map<std::string, SpellSlotCacheEntry> gSpellSlotCache;
    std::unordered_map<uint64_t, uint32_t> gSpellIdToSlotCache;

    // Lua function pointers
    lua_errorT lua_error = reinterpret_cast<lua_errorT>(Offsets::lua_error);
    lua_gettopT lua_gettop = reinterpret_cast<lua_gettopT>(Offsets::lua_gettop);
    lua_settopT lua_settop = reinterpret_cast<lua_settopT>(Offsets::lua_settop);
    lua_typeT lua_type = reinterpret_cast<lua_typeT>(Offsets::lua_type);
    lua_isstringT lua_isstring = reinterpret_cast<lua_isstringT>(Offsets::lua_isstring);
    lua_isnumberT lua_isnumber = reinterpret_cast<lua_isnumberT>(Offsets::lua_isnumber);
    lua_toflagT lua_toflag = reinterpret_cast<lua_toflagT>(Offsets::lua_toflag);
    lua_tostringT lua_tostring = reinterpret_cast<lua_tostringT>(Offsets::lua_tostring);
    lua_tonumberT lua_tonumber = reinterpret_cast<lua_tonumberT>(Offsets::lua_tonumber);
    lua_pushnumberT lua_pushnumber = reinterpret_cast<lua_pushnumberT>(Offsets::lua_pushnumber);
    lua_pushstringT lua_pushstring = reinterpret_cast<lua_pushstringT>(Offsets::lua_pushstring);
    lua_pushlstringT lua_pushlstring = reinterpret_cast<lua_pushlstringT>(Offsets::lua_pushlstring);
    lua_strlenT lua_strlen = reinterpret_cast<lua_strlenT>(Offsets::lua_strlen);
    lua_pushbooleanT lua_pushboolean = reinterpret_cast<lua_pushbooleanT>(Offsets::lua_pushboolean);
    lua_pushnilT lua_pushnil = reinterpret_cast<lua_pushnilT>(Offsets::lua_pushnil);
    lua_newtableT lua_newtable = reinterpret_cast<lua_newtableT>(Offsets::lua_newtable);
    lua_settableT lua_settable = reinterpret_cast<lua_settableT>(Offsets::lua_settable);
    luaL_refT luaL_ref = reinterpret_cast<luaL_refT>(Offsets::luaL_ref);
    lua_touserdataT lua_touserdata = reinterpret_cast<lua_touserdataT>(Offsets::lua_touserdata);
    lua_rawgetiT lua_rawgeti = reinterpret_cast<lua_rawgetiT>(Offsets::lua_rawgeti);
    luaL_unrefT luaL_unref = reinterpret_cast<luaL_unrefT>(Offsets::luaL_unref);

    bool IsValidAsciiString(const char *str) {
        if (str == nullptr || IsBadReadPtr(str, 1) != 0) {
            return false;
        }

        for (size_t i = 0; i < 256; ++i) {
            if (IsBadReadPtr(str + i, 1) != 0) {
                return false;
            }

            auto const ch = static_cast<unsigned char>(str[i]);
            if (ch == '\0') {
                return i > 0;
            }

            if (ch < 32 || ch > 126) {
                return false;
            }
        }

        return false;
    }

    std::string GetAddonOrFrameName(void *frame) {
        auto addonOrFrameName = std::string{"<unnamed>"};
        auto const framescriptObj = reinterpret_cast<uintptr_t *>(frame);

        if (framescriptObj == nullptr) {
            return addonOrFrameName;
        }

        if (IsBadReadPtr(framescriptObj, sizeof(uintptr_t) * 76) == 0) {
            auto const addonNamePtr = framescriptObj + 74;

            if (addonNamePtr != nullptr && addonNamePtr[1] != 0) {
                auto const namePtr = reinterpret_cast<const char *>(addonNamePtr[1]);
                if (namePtr != nullptr && IsBadReadPtr(namePtr, 1) == 0) {
                    addonOrFrameName = std::string(namePtr);
                }
            }
        }

        if (IsBadReadPtr(framescriptObj, sizeof(uintptr_t) * 39) == 0 && framescriptObj[38] != 0) {
            auto const frameName = reinterpret_cast<char *>(framescriptObj[38]);
            if (frameName != nullptr && IsValidAsciiString(frameName)) {
                addonOrFrameName = std::string(frameName);
            }
        }

        return addonOrFrameName;
    }


    uint32_t SpellIdAtSlot(uint32_t slot, uint32_t bookType) {
        if (slot >= 1024 || bookType > 1) {
            return 0;
        }
        auto const book = bookType == 0 ? Offsets::CGSpellBook_mKnownSpells : Offsets::CGSpellBook_mKnownPetSpells;
        return reinterpret_cast<uint32_t *>(static_cast<uint32_t>(book))[slot];
    }

    int32_t GetSpellSlotAndTypeForName(const char *spellName, uint32_t *spellType) {
        std::string key = spellName ? spellName : "";
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });

        if (!key.empty()) {
            auto const cacheIt = gSpellSlotCache.find(key);
            if (cacheIt != gSpellSlotCache.end()) {
                auto const &entry = cacheIt->second;
                if (SpellIdAtSlot(entry.slot, entry.type) == entry.spellId) {
                    if (spellType) {
                        *spellType = entry.type;
                    }
                    return entry.slot;
                }
            }
        }

        auto const getSpellSlotAndType = reinterpret_cast<GetSpellSlotAndTypeT>(Offsets::GetSpellSlotAndType);
        auto const slot = getSpellSlotAndType(spellName, spellType);

        if (slot >= 0 && slot < 1024 && spellType && !key.empty()) {
            if (auto const spellId = SpellIdAtSlot(slot, *spellType)) {
                gSpellSlotCache[key] = {slot, *spellType, spellId};
            }
        }

        return slot;
    }

    uint32_t GetSpellIdFromSpellName(const char *spellName) {
        uint32_t bookType;
        auto const spellSlot = GetSpellSlotAndTypeForName(spellName, &bookType);
        return spellSlot >= 0 && spellSlot < 1024 ? SpellIdAtSlot(spellSlot, bookType) : 0;
    }

    int32_t ConvertSpellIdToSpellSlot(uint32_t spellId, uint32_t bookType) {
        auto const cacheKey = (uint64_t(spellId) << 1) | (bookType & 0x1);

        auto const cacheIt = gSpellIdToSlotCache.find(cacheKey);
        if (cacheIt != gSpellIdToSlotCache.end() && SpellIdAtSlot(cacheIt->second, bookType) == spellId) {
            return static_cast<int32_t>(cacheIt->second);
        }

        for (uint32_t spellSlot = 0; spellSlot < 1024; spellSlot++) {
            if (SpellIdAtSlot(spellSlot, bookType) == spellId) {
                gSpellIdToSlotCache[cacheKey] = spellSlot;
                return static_cast<int32_t>(spellSlot);
            }
        }

        return -1;
    }

    void ClearSpellSlotCaches() {
        DEBUG_LOG("Clearing spell slot and spellId -> spell slot caches");
        gSpellSlotCache.clear();
        gSpellIdToSlotCache.clear();
    }


    bool SpellIsOnGcd(const game::SpellRec *spell) {
        if (spell->Id == 51714) {
            // power overwhelming gcd removed but client not updated
            return false;
        }

        return spell->StartRecoveryCategory == 133;
    }

    bool SpellIsChanneling(const game::SpellRec *spell) {
        return spell->AttributesEx & game::SPELL_ATTR_EX_IS_CHANNELED ||
               spell->AttributesEx & game::SPELL_ATTR_EX_IS_SELF_CHANNELED;
    }

    bool SpellIsTargeting(const game::SpellRec *spell) {
        return spell->Targets & game::SpellCastTargetFlags::TARGET_FLAG_SOURCE_LOCATION ||
               spell->Targets & game::SpellCastTargetFlags::TARGET_FLAG_DEST_LOCATION;
    }

    bool SpellIsOnSwing(const game::SpellRec *spell) {
        return spell->Attributes & game::SPELL_ATTR_ON_NEXT_SWING_1;
    }

    bool SpellIsAttackTradeskillOrEnchant(const game::SpellRec *spell) {
        return (
            spell->Id == 75 || // treat autoshot as a special spell to avoid trying to queue or failing to cast
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_ATTACK ||
            spell->Attributes & game::SpellAttributes::SPELL_ATTR_TRADESPELL ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_TRADE_SKILL ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_TRANS_DOOR ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_ENCHANT_ITEM ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_CREATE_ITEM ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_OPEN_LOCK ||
            spell->Effect[0] == game::SpellEffects::SPELL_EFFECT_OPEN_LOCK_ITEM);
    }

    bool SpellIsMounting(const game::SpellRec *spell) {
        for (int i = 0; i < 3; ++i) {
            if (spell->Effect[i] == game::SPELL_EFFECT_APPLY_AURA && spell->EffectApplyAuraName[i] == 78) {
                return true;
            }
        }
        return false;
    }

    namespace {
        struct SpellCooldown {
            uint32_t durationMs;
            uint32_t startMs; // 0 when the spell has no live cooldown
        };

        // The client writes duration and start only when the spell has a live cooldown (GCD included).
        SpellCooldown QuerySpellCooldown(uint32_t spellId) {
            uint32_t duration = 0;
            uint32_t startTime = 0;
            uint32_t enable = 0;

            auto const getSpellCooldown =
                reinterpret_cast<Spell_C_GetSpellCooldownT>(Offsets::Spell_C_GetSpellCooldown);
            getSpellCooldown(spellId, 0, &duration, &startTime, &enable);
            return {duration, startTime};
        }

        // a cooldown longer than the 1.5 second GCD is the spell's own
        bool IsOwnCooldown(SpellCooldown const &cooldown) {
            return cooldown.startMs != 0 && cooldown.durationMs > 1500;
        }
    }

    // if the spell is off cooldown, this will return the gcd, otherwise the cooldown
    uint32_t GetGcdOrCooldownForSpell(uint32_t spellId) {
        auto const duration = QuerySpellCooldown(spellId).durationMs;

        if (spellId == 51714 && duration == 1500) {
            // power overwhelming gcd removed but client not updated
            return 0;
        }

        return duration;
    }

    uint32_t GetRemainingCooldownForSpell(uint32_t spellId) {
        auto const cooldown = QuerySpellCooldown(spellId);
        if (!IsOwnCooldown(cooldown)) {
            return 0;
        }

        // the client keeps the start as the low 32 bits of its millisecond clock
        auto const elapsed = static_cast<uint32_t>(GetWowTimeMs()) - cooldown.startMs;
        return elapsed < cooldown.durationMs ? cooldown.durationMs - elapsed : 0;
    }

    bool IsSpellOnCooldown(uint32_t spellId) {
        return IsOwnCooldown(QuerySpellCooldown(spellId));
    }

    GuidString::GuidString(uint64_t guid) {
        std::snprintf(text_, sizeof(text_), "0x%016llX", static_cast<unsigned long long>(guid));
    }

    void PushGuidString(uintptr_t *luaState, uint64_t guid) {
        lua_pushstring(luaState, const_cast<char *>(GuidString{guid}.c_str()));
    }

    bool IsReadableMemory(const void *ptr, size_t size) {
        if (!ptr || size == 0) {
            return false;
        }

        auto current = reinterpret_cast<uintptr_t>(ptr);
        auto remaining = size;
        while (remaining > 0) {
            MEMORY_BASIC_INFORMATION mbi = {};
            if (VirtualQuery(reinterpret_cast<LPCVOID>(current), &mbi, sizeof(mbi)) == 0) {
                return false;
            }

            if (mbi.State != MEM_COMMIT) {
                return false;
            }

            if ((mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
                return false;
            }

            auto regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
            if (regionEnd <= current) {
                return false;
            }

            auto chunk = static_cast<size_t>(regionEnd - current);
            if (chunk > remaining) {
                chunk = remaining;
            }

            remaining -= chunk;
            current += chunk;
        }

        return true;
    }

    bool SafeReadMemory(const void *address, void *out, size_t size) {
        if (!out || size == 0) {
            return false;
        }

        if (!IsReadableMemory(address, size)) {
            return false;
        }

        std::memcpy(out, address, size);
        return true;
    }

    uint64_t GetUnitGuidFromString(const char *unitToken) {
        if (!unitToken) {
            return 0;
        }

        if (unitToken[0] == '\0') {
            return 0;
        }

        // The client resolves "player" only while the player object is in the object manager, which it is not
        // yet when addons load on the first login, nor briefly during some zone changes
        if (_stricmp(unitToken, "player") == 0) {
            return game::GetPlayerGuid();
        }

        // Resolve through the shared unit-token parser first so suffix forms
        // (owner/target/pet, mark1-mark8, nested forms) work consistently.
        auto const getGUIDFromName = reinterpret_cast<GetGUIDFromNameT>(Offsets::GetGUIDFromName);
        const uint64_t resolvedGuid = getGUIDFromName(unitToken);
        if (resolvedGuid != 0) {
            return resolvedGuid;
        }

        // Fallback: strict raw-hex parse when resolver returns 0.
        if (strncmp(unitToken, "0x", 2) == 0 || strncmp(unitToken, "0X", 2) == 0) {
            char *endPtr = nullptr;
            const auto parsed = std::strtoull(unitToken, &endPtr, 16);
            if (endPtr && *endPtr == '\0') {
                return static_cast<uint64_t>(parsed);
            }
        }

        return 0;
    }

    uint64_t GetUnitGuidFromLuaParam(uintptr_t *luaState, int paramIndex) {
        if (lua_isnumber(luaState, paramIndex)) {
            // Parameter is a GUID number
            return static_cast<uint64_t>(lua_tonumber(luaState, paramIndex));
        } else if (lua_isstring(luaState, paramIndex)) {
            // Parameter is a unit token or GUID string
            const char *unitToken = lua_tostring(luaState, paramIndex);
            return GetUnitGuidFromString(unitToken);
        }
        return 0;
    }

    float GetNameplateDistance() {
        auto const distanceSquared = *reinterpret_cast<float *>(Offsets::NameplateDistanceSq);
        return sqrtf(distanceSquared);
    }

    void SetNameplateDistance(float distance) {
        *reinterpret_cast<float *>(Offsets::NameplateDistanceSq) = distance * distance;
    }

    float GetChatBubbleDistance() {
        auto const distanceSquared = *reinterpret_cast<float *>(Offsets::ChatBubbleDistanceSq);
        return sqrtf(distanceSquared);
    }

    void SetChatBubbleDistance(float distance) {
        auto *addr = reinterpret_cast<float *>(Offsets::ChatBubbleDistanceSq);
        DWORD oldProtect;
        VirtualProtect(addr, sizeof(float), PAGE_EXECUTE_READWRITE, &oldProtect);
        *addr = distance * distance;
        VirtualProtect(addr, sizeof(float), oldProtect, &oldProtect);
    }

    bool IsTargetingTerrainSpell() {
        const auto s_needTargets = *reinterpret_cast<uint32_t *>(Offsets::SpellNeedsTargets);
        return (s_needTargets & game::SpellCastTargetFlags::TARGET_FLAG_SOURCE_LOCATION) ||
               (s_needTargets & game::SpellCastTargetFlags::TARGET_FLAG_DEST_LOCATION);
    }
}
