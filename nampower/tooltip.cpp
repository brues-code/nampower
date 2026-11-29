#include "main.hpp"

#include "cooldown.hpp"
#include "items.hpp"
#include "offsets.hpp"
#include "registration.hpp"

#include <intrin.h>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace Nampower {
    // ExpandSpellText: copies the spell's description into buffer with its tokens expanded
    using SpellParserParseTextT = bool (__fastcall *)(game::SpellRec *spellRec,
                                                      char *buffer,
                                                      int bufferSize,
                                                      uint32_t pet,
                                                      uint32_t level,
                                                      uint32_t aura,
                                                      uint32_t stack,
                                                      uint32_t unmodified);

    using CGTooltip_SetItemT = int (__fastcall *)(void *thisptr,
                                                  void *dummy_edx,
                                                  uint32_t itemId,
                                                  int **param_2,
                                                  int **param_3,
                                                  int param_4,
                                                  int param_5,
                                                  int param_6,
                                                  int param_7,
                                                  uint32_t param_8,
                                                  int ****param_9);

    CGTooltip_SetItemT CGTooltip_SetItemOriginal = nullptr;
    SpellParserParseTextT SpellParserParseTextOriginal = nullptr;

    static const std::unordered_map<uint32_t, uint32_t> gKnownSpellIcdSeconds = {
        {12322, 3}, // Unbridled Wrath
        {18137, 3}, // Shadowguard
        {28780, 1}, // The Eye of the Dead
        {44096, 2}, // Ancient Accord Passive
        {48003, 1}, // Burning Hatred
        {51061, 18}, // Uncontained Magic Passive
        {51272, 3}, // Wisdom of the Mak'aru Passive
        {52864, 1}, // Midnight Comet
        {52987, 8}, // Command Whelp Passive
        {52998, 5}, // Decayed Heart Passive
        {58182, 20}, // Parasite of Aln Passive
        {58226, 4}, // Nordrassil's Reprieve Passive
    };
    static uint32_t gActiveTooltipItemId = 0;

    int __fastcall CGTooltip_SetItemHook(void *thisptr,
                              void *dummy_edx,
                              uint32_t itemId,
                              int **param_2,
                              int **param_3,
                              int param_4,
                              int param_5,
                              int param_6,
                              int param_7,
                              uint32_t param_8,
                              int ****param_9) {
        auto const cgTooltipSetItem = CGTooltip_SetItemOriginal;
        gActiveTooltipItemId = itemId;

        auto const result = cgTooltipSetItem(thisptr, dummy_edx, itemId, param_2, param_3, param_4, param_5, param_6,
                                             param_7, param_8, param_9);

        gActiveTooltipItemId = 0;
        return result;
    }

    // the cooldown of an item's on-use spell, the longer of its own and its category's, or 0 for another spell
    static uint32_t GetTooltipItemCooldownDurationMs(uint32_t itemId, uint32_t spellId) {
        auto const detail = GetItemSpellCooldownDetail(itemId, spellId);
        if (!detail.itemHasActiveSpell) {
            return 0;
        }
        return detail.categoryDurationMs > detail.individualDurationMs ? detail.categoryDurationMs
                                                                       : detail.individualDurationMs;
    }

    static uint32_t GetKnownSpellIcdDurationMs(uint32_t spellId) {
        auto const it = gKnownSpellIcdSeconds.find(spellId);
        if (it == gKnownSpellIcdSeconds.end()) {
            return 0;
        }
        return it->second * 1000;
    }

    static bool AppendTooltipText(char *buffer, size_t bufferSize, const char *text) {
        if (!buffer || !text || bufferSize == 0) {
            return false;
        }

        auto const currentLength = std::strlen(buffer);
        auto const textLength = std::strlen(text);
        auto const maxLength = bufferSize - 1;

        if (currentLength >= maxLength || textLength > (maxLength - currentLength)) {
            return false;
        }

        std::strncat(buffer, text, textLength);
        return true;
    }

    static bool AppendTooltipDurationText(char *buffer,
                                          size_t bufferSize,
                                          const char *label,
                                          uint32_t durationMs) {
        if (durationMs == 0) {
            return false;
        }

        char text[32] = "";
        if (durationMs >= 60000) {
            std::snprintf(text, sizeof(text), " %s: %.1f min", label, durationMs / 60000.0f);
        } else {
            std::snprintf(text, sizeof(text), " %s: %u sec", label, static_cast<uint32_t>((durationMs + 500) / 1000));
        }

        return AppendTooltipText(buffer, bufferSize, text);
    }

    static bool AppendTooltipIcdText(char *buffer, size_t bufferSize, uint32_t durationMs) {
        if (durationMs == 0) {
            return false;
        }

        char text[24] = "";
        if (durationMs >= 60000) {
            std::snprintf(text, sizeof(text), " ICD: %.1fm", durationMs / 60000.0f);
        } else {
            std::snprintf(text, sizeof(text), " ICD: %us", static_cast<uint32_t>((durationMs + 500) / 1000));
        }

        return AppendTooltipText(buffer, bufferSize, text);
    }

    static bool AppendTooltipProcChanceText(char *buffer, size_t bufferSize, uint32_t procChance) {
        if (!buffer || procChance == 0 || procChance >= 100) {
            return false;
        }

        char procChanceText[16] = "";
        int procChanceTextLength = std::snprintf(procChanceText, sizeof(procChanceText), "%u%%", procChance);
        if (procChanceTextLength <= 0 || std::strstr(buffer, procChanceText) != nullptr) {
            return false;
        }

        char chanceText[24] = "";
        std::snprintf(chanceText, sizeof(chanceText), " Chance: %u%%", procChance);
        return AppendTooltipText(buffer, bufferSize, chanceText);
    }

    // True when the expansion is for a tooltip: the passive talent, spell, item and aura builders call it from
    // these return addresses. The craft and trainer descriptions, which Lua receives, are left as the client makes them.
    static bool IsTooltipExpansion(uintptr_t returnAddress) {
        switch (returnAddress) {
            case Offsets::ExpandSpellTextReturnPassiveTalent: // BuildPassiveTalent
            case Offsets::ExpandSpellTextReturnSpell: // BuildSpell
            case Offsets::ExpandSpellTextReturnItemSpell: // BuildItem, the item's spells
            case Offsets::ExpandSpellTextReturnItemSetBonus: // BuildItem, the set bonuses
            case Offsets::ExpandSpellTextReturnAura: // BuildAura
                return true;
            default:
                return false;
        }
    }

    bool __fastcall SpellParserParseTextHook(game::SpellRec *spellRec,
                                  char *buffer,
                                  int bufferSize,
                                  uint32_t pet,
                                  uint32_t level,
                                  uint32_t aura,
                                  uint32_t stack,
                                  uint32_t unmodified) {
        auto const returnAddress = reinterpret_cast<uintptr_t>(_ReturnAddress());
        auto const result = SpellParserParseTextOriginal(spellRec, buffer, bufferSize, pet, level, aura, stack,
                                                         unmodified);

        if (!result || !gUserSettings.enableEnhancedTooltips || !spellRec || !buffer || bufferSize <= 0 ||
            !IsTooltipExpansion(returnAddress)) {
            return result;
        }

        // Add item cooldown if on use spell
        if (gActiveTooltipItemId != 0) {
            AppendTooltipDurationText(buffer,
                                      static_cast<size_t>(bufferSize),
                                      "CD",
                                      GetTooltipItemCooldownDurationMs(gActiveTooltipItemId, spellRec->Id));
        }

        // Add ICD if available
        AppendTooltipIcdText(buffer, static_cast<size_t>(bufferSize), GetKnownSpellIcdDurationMs(spellRec->Id));

        // Add proc chance from dbc if available
        AppendTooltipProcChanceText(buffer, static_cast<size_t>(bufferSize), spellRec->procChance);

        return result;
    }

    const HookRegistration kHooks[] = {
        {Offsets::CGTooltip_SetItem, &CGTooltip_SetItemHook, &CGTooltip_SetItemOriginal},
        {Offsets::SpellParserParseText, &SpellParserParseTextHook, &SpellParserParseTextOriginal},
    };
}
