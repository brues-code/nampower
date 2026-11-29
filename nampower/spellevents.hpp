//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "main.hpp"

namespace Nampower {
    using UnitCombatLogDispelledT = void (__fastcall *)(uint64_t *casterGuid, uint64_t *targetGuid, uint32_t spellId);

    extern PacketHandlerT SpellDelayedOriginal;
    int __stdcall SpellDelayedHook(uint32_t *opCode, CDataStore *packet);

    extern LuaScriptT Script_SpellTargetUnitOriginal;
    uint32_t __fastcall Script_SpellTargetUnitHook(uintptr_t *luaState);

    extern Spell_C_SpellFailedT Spell_C_SpellFailedOriginal;
    void __fastcall Spell_C_SpellFailedHook(uint32_t spellId,
                                 game::SpellCastResult spellResult, int unk1, int unk2, bool failedByServer);

    extern PacketHandlerT CastResultHandlerOriginal;
    int __stdcall CastResultHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern PacketHandlerT SpellFailedOtherHandlerOriginal;
    int __stdcall SpellFailedOtherHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern FastCallPacketHandlerT SpellStartHandlerOriginal;
    int __fastcall SpellStartHandlerHook(uint32_t unk, uint32_t opCode, uint32_t unk2,
                              CDataStore *packet);

    extern FastCallPacketHandlerT PeriodicAuraLogHandlerOriginal;
    int __fastcall PeriodicAuraLogHandlerHook(uint32_t unk, uint32_t opCode, uint32_t unk2,
                                   CDataStore *packet);

    extern FastCallPacketHandlerT SpellNonMeleeDmgLogHandlerOriginal;
    int __fastcall SpellNonMeleeDmgLogHandlerHook(uint32_t unk, uint32_t opCode, uint32_t unk2,
                                       CDataStore *packet);

    extern PacketHandlerT SpellHealingLogHandlerOriginal;
    int __stdcall SpellHealingLogHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern PacketHandlerT SpellEnergizeLogHandlerOriginal;
    int __stdcall SpellEnergizeLogHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern PacketHandlerT ProcResistHandlerOriginal;
    int __stdcall ProcResistHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern PacketHandlerT SpellLogMissHandlerOriginal;
    int __stdcall SpellLogMissHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern PacketHandlerT SpellOrDamageImmuneHandlerOriginal;
    int __stdcall SpellOrDamageImmuneHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern UnitCombatLogDispelledT UnitCombatLogDispelledOriginal;
    void __fastcall UnitCombatLogDispelledHook(uint64_t *casterGuid, uint64_t *targetGuid, uint32_t spellId);
}