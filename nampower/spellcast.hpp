//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "game.hpp"
#include <Windows.h>
#include "main.hpp"

namespace Nampower {
    void CastQueuedNonGcdSpell();

    void CastQueuedNormalSpell();

    void CastQueuedSpells();

    void ReplayCast(const CastSpellParams &params);

    void TriggerSpellQueuedEvent(QueueEvents queueEventCode, uint32_t spellId);

    extern CGSpellBook_CastSpellT CGSpellBook_CastSpellOriginal;
    void __fastcall CGSpellBook_CastSpellHook(uint32_t spellSlot, int bookType,
                                   uint64_t target);

    extern CGActionBar_UseActionT CGActionBar_UseActionOriginal;
    void __fastcall CGActionBar_UseActionHook(uint32_t actionSlot, int param_2, int param_3);

    extern Spell_C_CastSpellT Spell_C_CastSpellOriginal;
    bool __fastcall Spell_C_CastSpellHook(uint32_t *casterUnit, uint32_t spellId,
                               game::CGItem_C *item,
                               std::uint64_t guid);

    extern CancelSpellT CancelSpellOriginal;
    void
    __fastcall CancelSpellHook(bool failed, bool notifyServer, game::SpellCastResult reason);

    extern SpellGoT SpellGoOriginal;
    void __fastcall SpellGoHook(uint64_t *itemGUID, uint64_t *casterGUID, uint32_t spellId,
                     CDataStore *packet);

    extern Spell_C_TargetSpellT Spell_C_TargetSpellOriginal;
    bool __fastcall Spell_C_TargetSpellHook(uint32_t *player,
                                 uint32_t *spellId,
                                 uint32_t unk3,
                                 float unk4);

    extern Spell_C_HandleTerrainClickT Spell_C_HandleTerrainClickOriginal;
    uint32_t __fastcall Spell_C_HandleTerrainClickHook(game::CTerrainClickEvent *event);

    extern CGWorldFrame_OnLayerTrackTerrainT CGWorldFrame_OnLayerTrackTerrainOriginal;
    void __fastcall CGWorldFrame_OnLayerTrackTerrainHook(void *thisptr, int dummy_edx,
                                              int param_1);

    extern SendCastT SendCastOriginal;
    void __fastcall SendCastHook(game::SpellCast *cast, char unk);

    void TriggerQuickcast();
}
