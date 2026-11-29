/*
    Copyright (c) 2017-2023, namreeb (legal@namreeb.org)
    All rights reserved.

    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
    list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
    ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
    WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
    ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
    (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
    LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
    ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
    (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

    The views and conclusions contained in the software and documentation are those
    of the authors and should not be interpreted as representing official policies,
    either expressed or implied, of the FreeBSD Project.
*/

#include "game.hpp"
#include "offsets.hpp"


#include <cstdint>

namespace game {
    bool EventHasListeners(uint32_t eventCode) {
        // The event table holds a 0x10-byte record per event code with its first listener node at +0xC.
        // A null node or one with the low bit set (the list terminator) means no listeners; this is the
        // test the client's own SignalEvent (0x703F50) makes before running any handler.
        auto const table = *reinterpret_cast<uintptr_t *>(Offsets::Framescript_EventObject_Data);
        auto const count = *reinterpret_cast<uint32_t *>(Offsets::Framescript_EventObject_Count);
        if (table == 0 || eventCode >= count) {
            return false;
        }

        auto const firstNode = *reinterpret_cast<uintptr_t *>(table + eventCode * 0x10 + 0xC);
        return firstNode != 0 && (firstNode & 1) == 0;
    }

    uintptr_t *GetObjectPtr(std::uint64_t guid) {
        uintptr_t *(__stdcall *getObjectPtr)(std::uint64_t) = reinterpret_cast<decltype(getObjectPtr)>(
                Offsets::GetObjectPtr);

        return getObjectPtr(guid);
    }

    CGPartyMemberInfo *GetPartyOrRaidMemberInfo(uint64_t guid) {
        auto const getPartyOrRaidMember = reinterpret_cast<CGGameUI_GetPartyOrRaidMemberT>(
                Offsets::CGGameUI_GetPartyOrRaidMember);
        return getPartyOrRaidMember(&guid);
    }

    CGPartyMemberPetInfo *GetPartyOrRaidPetInfo(uint64_t guid) {
        auto const getPartyOrRaidPet = reinterpret_cast<CGGameUI_GetPartyOrRaidPetT>(
                Offsets::CGGameUI_GetPartyOrRaidPet);
        return getPartyOrRaidPet(&guid);
    }


    uintptr_t *ClntObjMgrObjectPtr(TypeMask typeMask, std::uint64_t guid) {
        using ClntObjMgrObjectPtrT = uintptr_t* (__fastcall *)(TypeMask typeMask, const char *debugMessage, unsigned __int64 guid, int debugCode);
        auto const clntObjMgrObjectPtr = reinterpret_cast<ClntObjMgrObjectPtrT>(Offsets::ClntObjMgrObjectPtr);

        return clntObjMgrObjectPtr(typeMask, nullptr, guid, 0);
    }


    std::uint32_t GetCastTime(void *unit, uint32_t spellId) {
        auto const vmt = *reinterpret_cast<std::uint8_t **>(unit);
        int
        (__thiscall *getSpellCastingTime)(void *, uint32_t) = *reinterpret_cast<decltype(&getSpellCastingTime)>(vmt +
                                                                                                                4 *
                                                                                                                static_cast<std::uint32_t>(Offsets::GetCastingTimeIndex));

        return getSpellCastingTime(unit, spellId);
    }

    CDuration *GetDurationObject(uint32_t durationIndex) {
        auto const durationListPtr = *reinterpret_cast<std::uint32_t *>(Offsets::GetDurationObject);
        if (durationListPtr) {
            auto const durationObjectPtr = *reinterpret_cast<std::uint32_t *>(durationListPtr + durationIndex*4);
            if (durationObjectPtr) {
                return reinterpret_cast<CDuration *>(durationObjectPtr);
            }
        }
        return nullptr;
    }

    int GetSpellDuration(const SpellRec *spellRec, bool ignoreModifiers) {
        using Spell_C_GetDurationT = int (__fastcall *)(const SpellRec *spellRec, int unknownFlag, char ignoreModifiers);

        auto const getDuration = reinterpret_cast<Spell_C_GetDurationT>(Offsets::Spell_C_GetDuration);
        if (ignoreModifiers){
            return getDuration(spellRec, 1, 1);
        } else {
            return getDuration(spellRec, 1, 0);
        }
    }

    int GetSpellModifier(const SpellRec *spellRec, SpellModOp spellMod) {
        using Spell_C_GetSpellModifiersT = void (__fastcall *)(const SpellRec *spellRec, int *returnVal, SpellModOp modOp);

        auto const getModifiers = reinterpret_cast<Spell_C_GetSpellModifiersT>(Offsets::Spell_C_ApplySpellModifiers);
        auto modificationPercentage = 0;

        getModifiers(spellRec, &modificationPercentage, spellMod);

        return modificationPercentage;
    }

    const SpellRec *GetSpellInfo(uint32_t spellId) {
        auto const spellDb = reinterpret_cast<WowClientDB<SpellRec> *>(Offsets::SpellDb);

        if (spellId > spellDb->m_maxId || spellId <= 0)
            return nullptr;

        return spellDb->m_recordsById[spellId];
    }

    uint32_t GetItemId(CGItem_C *item) {
        return item->object.m_obj->m_entryID;
    }

    uintptr_t *GetObjectVFTable(uintptr_t *unit) {
        // Dereference once to get vtable pointer
        return *reinterpret_cast<uintptr_t **>(unit);
    }

    uintptr_t *GetPlayerInventoryPtr(uintptr_t *playerUnit) {
        // Access inventory at byte offset 0x1d38
        return playerUnit + 0x74E;
    }

    const char *GetSpellName(uint32_t spellId) {
        auto const spell = GetSpellInfo(spellId);

        if (!spell || spell->AttributesEx3 & SPELL_ATTR_EX3_NO_CASTING_BAR_TEXT)
            return "";

        auto const language = *reinterpret_cast<std::uint32_t *>(Offsets::Language);

        return spell->Name[language];
    }

    std::uint64_t ClntObjMgrGetActivePlayerGuid() {
        auto const getActivePlayer = reinterpret_cast<decltype(&ClntObjMgrGetActivePlayerGuid)>(
                Offsets::GetActivePlayer);

        return getActivePlayer();
    }

    std::uint64_t GetPlayerGuid() {
        auto const guid = ClntObjMgrGetActivePlayerGuid();
        if (guid != 0) {
            return guid;
        }

        return *reinterpret_cast<std::uint64_t *>(Offsets::SelectedCharacterGuid);
    }

    UnitFields *GetUnitFields(uintptr_t *unit) {
        // the CGUnit_C's field pointer sits at byte 0x110
        return unit ? *reinterpret_cast<UnitFields **>(reinterpret_cast<uint8_t *>(unit) + 0x110) : nullptr;
    }

    UnitFields *GetActivePlayerUnitFields() {
        auto const playerGuid = ClntObjMgrGetActivePlayerGuid();
        auto *playerUnit = GetObjectPtr(playerGuid);
        if (!playerUnit) {
            return nullptr;
        }

        return GetUnitFields(playerUnit);
    }

    std::uint64_t GetCurrentTargetGuid() {
        return *reinterpret_cast<uint64_t *>(Offsets::LockedTargetGuid);
    }

    C3Vector UnitGetPosition(uintptr_t *unit) {
        using GetPositionT = C3Vector* (__fastcall *)(void *thisptr, void *dummy_edx, C3Vector *outPos);
        auto getPos = reinterpret_cast<GetPositionT>((*reinterpret_cast<void ***>(unit))[5]); // vtable[0x14/4]
        C3Vector pos{};
        getPos(unit, nullptr, &pos);
        return pos;
    }

    uint64_t UnitGetGuid(uintptr_t *unit) {
        if (!unit) {
            return 0;
        }

        uint64_t guid = *reinterpret_cast<uint64_t *>(unit + 12);
        return guid;
    }

    uint32_t UnitGetPrecastSpellId(uintptr_t *unit) {
        if (!unit) {
            return 0;
        }

        return *reinterpret_cast<uint32_t *>(reinterpret_cast<uintptr_t>(unit) + 0xC8C);
    }

    float UnitGetCombatReach(uintptr_t *unit) {
        if (!unit) {
            return 0.0f;
        }

        auto *unitFields = GetUnitFields(unit);

        if (unitFields == nullptr) {
            return 0.0f;
        }

        return unitFields->combatReach;
    }

    uint64_t UnitGetTargetGuid(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        return unitFields ? unitFields->target : 0;
    }

    uint64_t UnitGetOwnerGuid(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        if (!unitFields) {
            return 0;
        }
        return unitFields->charmedBy ? unitFields->charmedBy : unitFields->createdBy;
    }

    // the charmed unit, else the summoned one, as the client resolves "pet" (GetGUIDFromName 0x515970)
    uint64_t UnitGetPetGuid(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        if (!unitFields) {
            return 0;
        }
        return unitFields->charm ? unitFields->charm : unitFields->summon;
    }

    uint64_t UnitGetOwnerGuidForGuid(uint64_t guid) {
        auto *unit = ClntObjMgrObjectPtr(static_cast<TypeMask>(TYPEMASK_UNIT | TYPEMASK_PLAYER), guid);
        return UnitGetOwnerGuid(unit);
    }

    uint64_t UnitGetTargetGuidForGuid(uint64_t guid) {
        auto *unit = ClntObjMgrObjectPtr(static_cast<TypeMask>(TYPEMASK_UNIT | TYPEMASK_PLAYER), guid);
        return UnitGetTargetGuid(unit);
    }

    uint64_t UnitGetPetGuidForGuid(uint64_t guid) {
        auto *unit = ClntObjMgrObjectPtr(static_cast<TypeMask>(TYPEMASK_UNIT | TYPEMASK_PLAYER), guid);
        return UnitGetPetGuid(unit);
    }

    bool UnitIsPvpFlagged(uintptr_t *unit) {
        if (!unit) {
            return false;
        }

        auto *unitFields = GetUnitFields(unit);

        if (unitFields == nullptr) {
            // we don't have attribute info.
            return false;
        }

        auto flags = unitFields->flags;
        return (flags & UNIT_FLAG_PVP);
    }

    bool UnitIsInCombat(uintptr_t *unit) {
        if (!unit) {
            return false;
        }

        auto *unitFields = GetUnitFields(unit);

        if (unitFields == nullptr) {
            // we don't have attribute info.
            return false;
        }

        auto flags = unitFields->flags;
        if ((flags & UNIT_FLAG_IN_COMBAT) != 0) {
            return true;
        } else {
            return false;
        }
    }

    bool UnitIsBuffCapped(uintptr_t *unit) {
        if (!unit) {
            return false;
        }

        auto *unitFields = GetUnitFields(unit);
        if (!unitFields) {
            return false;
        }

        for (int i = 31; i >= 0; --i) {
            if (unitFields->aura[i] == 0) {
                return false;
            }
        }

        return true;
    }

    bool UnitIsDebuffCapped(uintptr_t *unit) {
        if (!unit) {
            return false;
        }

        auto *unitFields = GetUnitFields(unit);
        if (!unitFields) {
            return false;
        }

        for (int i = 47; i >= 32; --i) {
            if (unitFields->aura[i] == 0) {
                return false;
            }
        }

        return true;
    }

    char *UnitGetName(uintptr_t *unit) {
        if (!unit) {
            return nullptr;
        }

        using CGUnitGetNameT = char *(__thiscall *)(uintptr_t *this_ptr, uint32_t flag);
        auto const GetUnitName = reinterpret_cast<CGUnitGetNameT>(Offsets::CGUnitGetUnitName);
        return GetUnitName(unit, 0);
    }

    bool UnitCanAttackUnit(uintptr_t *unit1, uintptr_t *unit2) {
        if (unit1 == nullptr || unit2 == nullptr) {
            return false;
        }

        using CGUnitCanAttackT = bool (__thiscall *)(uintptr_t *this_ptr, uintptr_t *unit);
        auto const canAttackFn = reinterpret_cast<CGUnitCanAttackT>(Offsets::CGUnitCanAttack);
        return canAttackFn(unit1, unit2);
    }

    bool PlayerCanAttackUnit(uintptr_t *unit) {
        auto playerGuid = ClntObjMgrGetActivePlayerGuid();
        if (!playerGuid) return false;
        auto playerUnit = GetObjectPtr(playerGuid);
        return playerUnit && UnitCanAttackUnit(playerUnit, unit);
    }

    uint32_t UnitGetMountDisplayId(uintptr_t *unit) {
        if (!unit) {
            return 0;
        }

        auto *unitFields = GetUnitFields(unit);
        if (!unitFields) {
            return 0;
        }

        return unitFields->mountDisplayId;
    }

    uint64_t GetCorpseOwner(uintptr_t *corpse) {
        if (!corpse) {
            return 0;
        }

        auto *corpseFields = *reinterpret_cast<CorpseFields **>(corpse + 68);
        if (!corpseFields) {
            return 0;
        }

        return corpseFields->owner;
    }
}
