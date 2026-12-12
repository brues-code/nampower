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

    bool ObjectManagerExists() {
        return *reinterpret_cast<void **>(Offsets::ObjectManager) != nullptr;
    }

    uintptr_t *GetObjectPtr(std::uint64_t guid) {
        // the client's lookup (0x464890) reads the manager without a null check for any nonzero GUID
        if (!ObjectManagerExists()) {
            return nullptr;
        }

        uintptr_t *(__stdcall *getObjectPtr)(std::uint64_t) = reinterpret_cast<decltype(getObjectPtr)>(
                Offsets::GetObjectPtr);

        return getObjectPtr(guid);
    }

    CGPartyMemberInfo *GetPartyOrRaidMemberInfo(uint64_t guid) {
        using GetPartyOrRaidMemberT = CGPartyMemberInfo *(__fastcall *)(uint64_t *guid);
        return reinterpret_cast<GetPartyOrRaidMemberT>(Offsets::CGGameUI_GetPartyOrRaidMember)(&guid);
    }

    CGPartyMemberPetInfo *GetPartyOrRaidPetInfo(uint64_t guid) {
        using GetPartyOrRaidPetT = CGPartyMemberPetInfo *(__fastcall *)(uint64_t *guid);
        return reinterpret_cast<GetPartyOrRaidPetT>(Offsets::CGGameUI_GetPartyOrRaidPet)(&guid);
    }

    uintptr_t *ClntObjMgrObjectPtr(TypeMask typeMask, std::uint64_t guid) {
        if (!ObjectManagerExists()) {
            return nullptr;
        }

        using ClntObjMgrObjectPtrT = uintptr_t* (__fastcall *)(TypeMask typeMask, const char *debugMessage, unsigned __int64 guid, int debugCode);
        auto const clntObjMgrObjectPtr = reinterpret_cast<ClntObjMgrObjectPtrT>(Offsets::ClntObjMgrObjectPtr);

        return clntObjMgrObjectPtr(typeMask, nullptr, guid, 0);
    }


    std::uint32_t GetCastTime(void *unit, uint32_t spellId) {
        // slot 0x2D of the unit's vtable
        using GetSpellCastingTimeT = int (__thiscall *)(void *unit, uint32_t spellId);
        return (*reinterpret_cast<GetSpellCastingTimeT **>(unit))[0x2D](unit, spellId);
    }

    int GetSpellDuration(const SpellRec *spellRec, bool ignoreModifiers) {
        // pet selects the pet's level for the duration row's per-level term, else the player's
        using Spell_C_GetDurationT = int (__fastcall *)(const SpellRec *spellRec, uint8_t pet, uint8_t unmodified);

        auto const getDuration = reinterpret_cast<Spell_C_GetDurationT>(Offsets::Spell_C_GetDuration);
        return getDuration(spellRec, 0, ignoreModifiers ? 1 : 0);
    }

    const SpellRec *GetSpellInfo(uint32_t spellId) {
        return spellId != 0 ? GetDbRecord<SpellRec>(Offsets::SpellDb, spellId) : nullptr;
    }

    uint32_t GetItemId(CGItem_C *item) {
        return item->object.m_obj->m_entryID;
    }

    uintptr_t *GetPlayerInventoryPtr(uintptr_t *playerUnit) {
        // Access inventory at byte offset 0x1d38
        return playerUnit + 0x74E;
    }

    const char *GetSpellName(uint32_t spellId) {
        auto const spell = GetSpellInfo(spellId);

        if (!spell || spell->AttributesEx3 & SPELL_ATTR_EX3_NO_CASTING_BAR_TEXT)
            return "";

        return spell->Name[GetLanguage()];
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

    uint8_t *GetPlayerFields(uintptr_t *playerUnit) {
        // the CGPlayer_C's player field pointer sits at byte 0xE68
        return playerUnit ? *reinterpret_cast<uint8_t **>(reinterpret_cast<uint8_t *>(playerUnit) + 0xE68) : nullptr;
    }

    uint32_t GetLanguage() {
        return *reinterpret_cast<uint32_t *>(Offsets::Language);
    }

    uintptr_t *GetActivePlayerUnit() {
        return GetObjectPtr(ClntObjMgrGetActivePlayerGuid());
    }

    UnitFields *GetActivePlayerUnitFields() {
        return GetUnitFields(GetActivePlayerUnit());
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

    uint32_t UnitGetMovementFlags(uintptr_t *unit) {
        // the flags of the unit's movement info, at byte 0x9E8
        return unit ? *reinterpret_cast<uint32_t *>(reinterpret_cast<uintptr_t>(unit) + 0x9E8) : 0;
    }

    uint32_t UnitGetPrecastSpellId(uintptr_t *unit) {
        if (!unit) {
            return 0;
        }

        return *reinterpret_cast<uint32_t *>(reinterpret_cast<uintptr_t>(unit) + 0xC8C);
    }

    float UnitGetCombatReach(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        return unitFields ? unitFields->combatReach : 0.0f;
    }

    uint64_t UnitGetTargetGuid(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        return unitFields ? unitFields->target : 0;
    }

    static uint64_t UnitGetOwnerGuid(uintptr_t *unit) {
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

    bool UnitIsPvpUi(uintptr_t *unit) {
        using IsPVPUIT = bool (__thiscall *)(uintptr_t *unit);
        return unit && reinterpret_cast<IsPVPUIT>(Offsets::CGUnit_C_IsPVPUI)(unit);
    }

    bool UnitIsInCombat(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        return unitFields && (unitFields->flags & UNIT_FLAG_IN_COMBAT) != 0;
    }

    // whether every aura slot from first to last holds an aura
    static bool UnitAuraSlotsFull(uintptr_t *unit, int first, int last) {
        auto const *unitFields = GetUnitFields(unit);
        if (!unitFields) {
            return false;
        }
        for (int i = first; i <= last; ++i) {
            if (unitFields->aura[i] == 0) {
                return false;
            }
        }
        return true;
    }

    bool UnitIsBuffCapped(uintptr_t *unit) {
        return UnitAuraSlotsFull(unit, 0, 31);
    }

    bool UnitIsDebuffCapped(uintptr_t *unit) {
        return UnitAuraSlotsFull(unit, 32, 47);
    }

    uint32_t UnitGetMountDisplayId(uintptr_t *unit) {
        auto const *unitFields = GetUnitFields(unit);
        return unitFields ? unitFields->mountDisplayId : 0;
    }

    uint64_t GetCorpseOwner(uintptr_t *corpse) {
        // a corpse's fields open with its owner's GUID, behind the same field pointer as a unit's (byte 0x110)
        auto const fields = corpse ? *reinterpret_cast<uint64_t **>(reinterpret_cast<uint8_t *>(corpse) + 0x110)
                                   : nullptr;
        return fields ? *fields : 0;
    }
}
