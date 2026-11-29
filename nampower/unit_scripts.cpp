//
// Created by pmacc on 4/7/2026.
//

#include "main.hpp"
#include "helper.hpp"
#include "lua_refs.hpp"
#include "offsets.hpp"
#include "party_member_fields.hpp"
#include "unit_fields.hpp"
#include "registration.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Nampower {
    GetGUIDFromNameT GetGUIDFromNameOriginal = nullptr;
    LuaScriptT Script_SetRaidTargetOriginal = nullptr;
    LuaScriptT CSimpleFrame_GetNameOriginal = nullptr;

    // Reusable table references to reduce memory allocations
    static int unitDataTableRef = LUA_REFNIL;

    // Maps to store separate references for each array field name (for Field functions)
    static std::unordered_map<std::string, int> unitFieldsArrayFieldRefs;
    static std::unordered_map<std::string, int> partyMemberArrayFieldRefs;
    static std::unordered_map<std::string, int> partyMemberPetArrayFieldRefs;

    // Maps to store separate references for nested array fields (for main table functions)
    static std::unordered_map<std::string, int> unitFieldsNestedArrayRefs;

    uint32_t __fastcall Script_GetRaidTargets(uintptr_t *luaState) {
        auto raidTargets =
            reinterpret_cast<uint64_t *>(static_cast<uint32_t>(Offsets::CGRaidInfo_m_raidtargets));

        lua_newtable(luaState);

        // an empty mark has no entry, so it reads as nil
        for (uint32_t i = 0; i < 8; ++i) {
            if (raidTargets[i] == 0) {
                continue;
            }
            lua_pushnumber(luaState, i + 1);
            PushGuidString(luaState, raidTargets[i]);
            lua_settable(luaState, -3);
        }

        return 1;
    }

    uint32_t __fastcall Script_GetUnitData(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1)) {
            lua_error(luaState, "Usage: GetUnitData(unitToken, [copy]) - unitToken can be 'player', 'target', 'pet', etc., or a GUID string");
            return 0;
        }

        const char *unitToken = lua_tostring(luaState, 1);

        bool useCopy = false;
        if (lua_isnumber(luaState, 2)) {
            useCopy = static_cast<int>(lua_tonumber(luaState, 2)) != 0;
        }

        uint64_t guid = GetUnitGuidFromString(unitToken);

        if (guid == 0) {
            lua_pushnil(luaState);
            return 1;
        }

        // the unit fields exist only on units
        auto unit = game::ClntObjMgrObjectPtr(game::TYPEMASK_UNIT, guid);
        if (!unit) {
            lua_pushnil(luaState);
            return 1;
        }

        auto *unitFields = game::GetUnitFields(unit);
        if (!unitFields) {
            lua_pushnil(luaState);
            return 1;
        }

        if (useCopy) {
            lua_newtable(luaState);
        } else {
            GetTableRef(luaState, unitDataTableRef);
        }

        PushAllFields(luaState, unitFields, unitFieldSet, useCopy ? nullptr : &unitFieldsNestedArrayRefs);

        return 1;
    }

    uint32_t __fastcall Script_GetUnitField(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1) || !lua_isstring(luaState, 2)) {
            lua_error(luaState, "Usage: GetUnitField(unitToken, fieldName, [copy]) - unitToken can be 'player', 'target', 'pet', etc., or a GUID string");
            return 0;
        }

        const char *unitToken = lua_tostring(luaState, 1);
        const char *fieldName = lua_tostring(luaState, 2);

        bool useCopy = false;
        if (lua_isnumber(luaState, 3)) {
            useCopy = static_cast<int>(lua_tonumber(luaState, 3)) != 0;
        }

        uint64_t guid = GetUnitGuidFromString(unitToken);

        if (guid == 0) {
            lua_pushnil(luaState);
            return 1;
        }

        // the unit fields exist only on units; a group member out of range has only its group record
        auto unit = game::ClntObjMgrObjectPtr(game::TYPEMASK_UNIT, guid);
        if (!unit) {
            if (auto *info = game::GetPartyOrRaidMemberInfo(guid)) {
                if (!PushFieldByName(luaState, info, partyMemberFieldSet, fieldName,
                                     useCopy ? nullptr : &partyMemberArrayFieldRefs)) {
                    lua_pushnil(luaState);
                }
                return 1;
            }
            if (auto *info = game::GetPartyOrRaidPetInfo(guid)) {
                if (!PushFieldByName(luaState, info, partyMemberPetFieldSet, fieldName,
                                     useCopy ? nullptr : &partyMemberPetArrayFieldRefs)) {
                    lua_pushnil(luaState);
                }
                return 1;
            }
            lua_pushnil(luaState);
            return 1;
        }

        auto *unitFields = game::GetUnitFields(unit);
        if (!unitFields) {
            lua_pushnil(luaState);
            return 1;
        }

        if (PushFieldByName(luaState, unitFields, unitFieldSet, fieldName, useCopy ? nullptr : &unitFieldsArrayFieldRefs)) {
            return 1;
        }

        lua_error(luaState, "Unknown field name");
        return 0;
    }

    uint32_t __fastcall Script_SetMouseoverUnit(uintptr_t *luaState) {
        uint64_t guid = 0;
        if (lua_isstring(luaState, 1)) {
            const char *unitToken = lua_tostring(luaState, 1);
            auto const getGUIDFromName = reinterpret_cast<GetGUIDFromNameT>(Offsets::GetGUIDFromName);
            guid = getGUIDFromName(unitToken);
        }

        auto const handleObjectTrackChange = reinterpret_cast<CGGameUI_HandleObjectTrackChangeT>(
            Offsets::CGGameUI_HandleObjectTrackChange);
        handleObjectTrackChange(guid, 0, 0);

        auto const mouseoverLow = *reinterpret_cast<uint32_t *>(Offsets::MouseoverGuidLow);
        auto const mouseoverHigh = *reinterpret_cast<uint32_t *>(Offsets::MouseoverGuidHigh);

        if (mouseoverLow != 0 || mouseoverHigh != 0) {
            lua_pushnumber(luaState, 1);
        } else {
            lua_pushnil(luaState);
        }

        return 1;
    }

    // Puts the unit's mark in slot 0-7 of the client's raid target table, or clears it for any other slot, as the
    // server's MSG_RAID_TARGET_UPDATE would (0x4BA220): a unit holds one mark, the nameplates of the old and new
    // holders refresh, and RAID_TARGET_UPDATE fires so the target frame and addons see it. False when the GUID
    // names no unit.
    bool SetLocalRaidTarget(uint64_t targetGuid, int32_t slot) {
        auto const targetUnit = targetGuid ? game::ClntObjMgrObjectPtr(game::TYPEMASK_UNIT, targetGuid) : nullptr;
        if (!targetUnit) {
            return false;
        }

        using CGUnit_C_NamePlateUpdateRaidTargetT = void (__thiscall *)(uintptr_t *thisPtr);
        auto const namePlateUpdateRaidTarget =
            reinterpret_cast<CGUnit_C_NamePlateUpdateRaidTargetT>(
                static_cast<uint32_t>(Offsets::CGUnit_C_NamePlateUpdateRaidTarget));

        auto const raidTargets =
            reinterpret_cast<uint64_t *>(static_cast<uint32_t>(Offsets::CGRaidInfo_m_raidtargets));

        auto const isMarkSlot = slot >= 0 && slot < 8;
        if (isMarkSlot && raidTargets[slot] == targetGuid) {
            return true;
        }

        bool changed = false;

        // a unit holds at most one mark
        for (uint32_t i = 0; i < 8; ++i) {
            if (raidTargets[i] == targetGuid) {
                raidTargets[i] = 0;
                changed = true;
            }
        }

        if (isMarkSlot) {
            // the mark moves off the unit that held it
            auto const previousTargetGuid = raidTargets[slot];
            raidTargets[slot] = targetGuid;
            changed = true;
            if (previousTargetGuid != 0) {
                if (auto const previousTargetUnit =
                        game::ClntObjMgrObjectPtr(game::TYPEMASK_UNIT, previousTargetGuid)) {
                    namePlateUpdateRaidTarget(previousTargetUnit);
                }
            }
        }

        if (changed) {
            namePlateUpdateRaidTarget(targetUnit);
            auto const signalEvent = reinterpret_cast<SignalEventT>(Offsets::SignalEvent);
            signalEvent(game::RAID_TARGET_UPDATE);
        }
        return true;
    }

    uint32_t __fastcall Script_SetLocalRaidTargetIndex(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1) || !lua_isnumber(luaState, 2)) {
            lua_error(luaState, "Usage: SetLocalRaidTargetIndex(unitStr, raidTargetIndex)");
            return 0;
        }

        // 1-8 picks a mark, 0 clears the unit's mark
        auto const raidTargetIndex = static_cast<int32_t>(lua_tonumber(luaState, 2));
        if (raidTargetIndex < 0 || raidTargetIndex > 8) {
            lua_error(luaState, "SetLocalRaidTargetIndex: raidTargetIndex must be in range 0-8");
            return 0;
        }

        auto const set = SetLocalRaidTarget(GetUnitGuidFromString(lua_tostring(luaState, 1)), raidTargetIndex - 1);
        lua_pushnumber(luaState, set ? 1 : 0);
        return 1;
    }

    uint32_t __fastcall Script_SetRaidTargetHook(uintptr_t *luaState) {
        auto activePlayerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto const numRaidMembers =
            *reinterpret_cast<uint32_t *>(static_cast<uint32_t>(Offsets::CGRaidInfo_m_numRaidMembers));

        using CGPartyInfo_NumMembersT = int (__fastcall *)();
        auto const numPartyMembers =
            reinterpret_cast<CGPartyInfo_NumMembersT>(static_cast<uint32_t>(Offsets::CGPartyInfo_NumMembers));
        auto const partyMemberCount = numPartyMembers();

        // if not in party or raid use local version, with the stock arguments: an index outside 1-8 clears, and
        // nothing is returned
        if (gUserSettings.enableLocalSetRaidTarget &&
            (activePlayerGuid == 0 || (numRaidMembers == 0 && partyMemberCount == 0))) {
            if (!lua_isstring(luaState, 1) || !lua_isnumber(luaState, 2)) {
                lua_error(luaState, "Usage: SetRaidTarget(unit, index)");
                return 0;
            }
            SetLocalRaidTarget(GetUnitGuidFromString(lua_tostring(luaState, 1)),
                               static_cast<int32_t>(lua_tonumber(luaState, 2)) - 1);
            return 0;
        }

        auto const original = Script_SetRaidTargetOriginal;
        return original(luaState);
    }

    uint32_t __fastcall Script_GetUnitGUID(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1)) {
            lua_error(luaState, "Usage: GetUnitGUID(unitToken)");
            return 0;
        }

        const uint64_t guid = GetUnitGuidFromString(lua_tostring(luaState, 1));
        if (guid == 0) {
            lua_pushnil(luaState);
        } else {
            PushGuidString(luaState, guid);
        }

        return 1;
    }

    uint64_t __fastcall GetGUIDFromNameHook(const char *nameStr) {
        auto const original = GetGUIDFromNameOriginal;

        if (!nameStr || nameStr[0] == '\0') {
            return 0;
        }

        const size_t tokenLen = std::strlen(nameStr);
        const bool isHexToken = (nameStr[0] == '0' && (nameStr[1] == 'x' || nameStr[1] == 'X'));
        const bool isMarkToken = _strnicmp(nameStr, "mark", 4) == 0;

        if (isMarkToken) {
            const char digit = nameStr[4];
            if (digit >= '1' && digit <= '8' && nameStr[5] == '\0') {
                const uint32_t markIndex = static_cast<uint32_t>(digit - '1');
                auto const markGuids = reinterpret_cast<uint64_t *>(static_cast<uintptr_t>(Offsets::CGRaidInfo_m_raidtargets));
                return markGuids[markIndex];
            }
        }

        // The original raises for a token that starts with none of its prefixes, which a mark token never does, so
        // it would raise before the suffix forms below (mark1target, mark1pet) were reached
        if (!isHexToken && !isMarkToken) {
            uint64_t result = original(nameStr);
            if (result != 0) {
                return result;
            }
        }

        if (isHexToken) {
            if (tokenLen < 18) {
                return 0;
            }

            char guidHex[17] = {};
            std::memcpy(guidHex, nameStr + 2, 16);
            if (!std::all_of(guidHex, guidHex + 16,
                             [](unsigned char c) { return std::isxdigit(c) != 0; })) {
                return 0;
            }

            const uint64_t parsedGuid = std::strtoull(guidHex, nullptr, 16);
            const char *const hexSuffix = nameStr + 18;

            if (_stricmp(hexSuffix, "owner") == 0) {
                return game::UnitGetOwnerGuidForGuid(parsedGuid);
            }

            if (_stricmp(hexSuffix, "target") == 0) {
                return game::UnitGetTargetGuidForGuid(parsedGuid);
            }

            if (_stricmp(hexSuffix, "pet") == 0) {
                return game::UnitGetPetGuidForGuid(parsedGuid);
            }

            return parsedGuid;
        }

        if (tokenLen <= 0x14) {
            auto resolveBaseGuid = [&](size_t suffixLen) -> uint64_t {
                char buf[0x15] = {};
                std::memcpy(buf, nameStr, tokenLen - suffixLen);
                auto const hooked = reinterpret_cast<GetGUIDFromNameT>(
                    static_cast<uint32_t>(Offsets::GetGUIDFromName));
                return hooked(buf);
            };

            if (tokenLen > 5 && _stricmp(nameStr + tokenLen - 5, "owner") == 0) {
                const uint64_t baseGuid = resolveBaseGuid(5);
                return game::UnitGetOwnerGuidForGuid(baseGuid);
            }

            if (tokenLen > 6 && _stricmp(nameStr + tokenLen - 6, "target") == 0) {
                const uint64_t baseGuid = resolveBaseGuid(6);
                return game::UnitGetTargetGuidForGuid(baseGuid);
            }

            if (tokenLen > 3 && _stricmp(nameStr + tokenLen - 3, "pet") == 0) {
                const uint64_t baseGuid = resolveBaseGuid(3);
                return game::UnitGetPetGuidForGuid(baseGuid);
            }
        }

        return 0;
    }

    uint32_t __fastcall CSimpleFrame_GetNameHook(uintptr_t *luaState) {
        // the script type id of Region (s_regionTypeId), which the client hands out on first use from s_lastTypeId
        static auto lastTypeId = reinterpret_cast<uint32_t *>(0x00CEEF6C);
        static auto regionTypeId = reinterpret_cast<uint32_t *>(0x00CF0C3C);

        if (*regionTypeId == 0) {
            *lastTypeId = *lastTypeId + 1;
            *regionTypeId = *lastTypeId;
        }
        uint32_t typeId = *regionTypeId;

        uintptr_t *frameObj = nullptr;
        uintptr_t *vtable = nullptr;

        int luaArgType = lua_type(luaState, 1);
        if (luaArgType == LUA_TTABLE) {
            lua_rawgeti(luaState, 1, 0);

            frameObj = reinterpret_cast<uintptr_t *>(lua_touserdata(luaState, -1));
            lua_settop(luaState, -2);

            if (frameObj == nullptr) {
                lua_error(luaState, "Attempt to find 'this' in non-frame table");
            } else if (!IsReadableMemory(frameObj, sizeof(uintptr_t))) {
                lua_pushnil(luaState);
                return 1;
            } else {
                vtable = reinterpret_cast<uintptr_t *>(*frameObj);
                if (!IsReadableMemory(vtable, 5 * sizeof(uintptr_t))) {
                    lua_pushnil(luaState);
                    return 1;
                }
                using IsTypeT = char (__thiscall *)(uintptr_t *thisPtr, uint32_t typeId);
                auto isType = reinterpret_cast<IsTypeT>(vtable[4]);
                if (isType(frameObj, typeId) == 0) {
                    lua_error(luaState, "Wrong object type for member function");
                }
            }
        } else {
            lua_error(luaState, "Attempt to find 'this' in non-table value");
        }

        if (lua_isnumber(luaState, 2) && static_cast<int>(lua_tonumber(luaState, 2)) != 0) {
            // only a nameplate has the unit GUID, at +0x4E8 (CGNamePlateFrame::Bind 0x7CB6D0); other frames are
            // smaller or hold something else there
            if (reinterpret_cast<uintptr_t>(vtable) != static_cast<uintptr_t>(Offsets::NamePlateVtable)) {
                lua_pushnil(luaState);
            } else {
                uint32_t guidLow = frameObj[0x13a];
                uint32_t guidHigh = frameObj[0x13b];
                uint64_t guid = (static_cast<uint64_t>(guidHigh) << 32) | guidLow;
                PushGuidString(luaState, guid);
            }
        } else {
            using GetNameT = char *(__thiscall *)(uintptr_t *thisPtr);
            auto getName = reinterpret_cast<GetNameT>(vtable[1]);
            char *name = getName(frameObj);

            if (name != nullptr && name[0] != '\0') {
                lua_pushstring(luaState, name);
            } else {
                lua_pushnil(luaState);
            }
        }

        return 1;
    }

    const HookRegistration kHooks[] = {
        {Offsets::GetGUIDFromName, &GetGUIDFromNameHook, &GetGUIDFromNameOriginal},
        {Offsets::Script_SetRaidTarget, &Script_SetRaidTargetHook, &Script_SetRaidTargetOriginal},
        {Offsets::CSimpleFrame_GetName, &CSimpleFrame_GetNameHook, &CSimpleFrame_GetNameOriginal},
    };

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"GetRaidTargets", &Script_GetRaidTargets},
        {"GetUnitData", &Script_GetUnitData},
        {"GetUnitField", &Script_GetUnitField},
        {"SetMouseoverUnit", &Script_SetMouseoverUnit},
        {"SetLocalRaidTargetIndex", &Script_SetLocalRaidTargetIndex},
        {"GetUnitGUID", &Script_GetUnitGUID},
    };
}
