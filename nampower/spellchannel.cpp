//
// Created by pmacc on 9/21/2024.
//

#include "custom_events.hpp"
#include "main.hpp"
#include "spellcast.hpp"
#include "logging.hpp"
#include "offsets.hpp"
#include "helper.hpp"
#include "registration.hpp"

namespace Nampower {
    PacketHandlerT SpellChannelStartHandlerOriginal = nullptr;
    PacketHandlerT SpellChannelUpdateHandlerOriginal = nullptr;

    void TriggerSpellChannelStartEvent(uint32_t spellId, int32_t duration) {

        auto playerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto playerUnit = game::GetObjectPtr(playerGuid);
        auto unitTargetGuid = game::UnitGetTargetGuid(playerUnit); // channel target guid gets updated later

        GuidString const targetGuidStr{unitTargetGuid};

        FireCustomEvent(
            CustomEvent::SPELL_CHANNEL_START,
            "%d%s%d",
            spellId,
            targetGuidStr.c_str(),
            duration);

    }

    void TriggerSpellChannelUpdateEvent(uint32_t spellId, uint32_t channelRemainingTime) {

        auto const *playerFields = game::GetActivePlayerUnitFields();
        GuidString const targetGuidStr{playerFields ? playerFields->channelObject : 0};

        FireCustomEvent(
            CustomEvent::SPELL_CHANNEL_UPDATE,
            "%d%s%d",
            spellId,
            targetGuidStr.c_str(),
            channelRemainingTime);

    }

    int __stdcall SpellChannelStartHandlerHook(uint32_t *opCode, CDataStore *packet) {
        auto const rpos = packet->m_read;

        uint32_t spellId = 0;
        packet->Get(spellId);

        // signed, as the client tests it (0x6E7574)
        int32_t duration = 0;
        packet->Get(duration);

        packet->m_read = rpos;

        DEBUG_LOG("Channel start: " << game::GetSpellName(spellId) << " duration " << duration);

        if (duration > 0) {
            // check if spell has "Far sight" flag which is used on mind control style abilities
            auto spell = game::GetSpellInfo(spellId);
            if (spell && !(spell->AttributesEx & game::SPELL_ATTR_EX_TOGGLE_FARSIGHT ||
                           spellId == 19832 || // bwl orb spell
                           spellId == 23014 || // bwl orb spell
                           spellId == 13180) // mind control cap
                    ) {
                auto const channelMs = static_cast<uint32_t>(duration);
                auto currentTimeMs = GetTime();
                gCastData.channeling = true;
                gCastData.channelStartMs = currentTimeMs;
                gCastData.channelEndMs = currentTimeMs + channelMs;
                gCastData.channelSpellId = spellId;
                gCastData.channelDuration = channelMs;

                // the duration the client expects with the player's duration modifiers, so the ratio to the
                // server's duration is the haste alone
                auto const expectedDuration = game::GetSpellDuration(spell, false);

                float durationReduction = 1.0f;

                if (expectedDuration > 0) {
                    durationReduction = float(channelMs) / float(expectedDuration);
                } else {
                    DEBUG_LOG("Invalid expected duration of " << expectedDuration << " for "
                                                             << game::GetSpellName(spellId));
                }

                uint32_t amplitude = spell->EffectAmplitude[0];
                if (amplitude <= 0 || amplitude > channelMs) {
                    amplitude = spell->EffectAmplitude[1];
                }
                if (amplitude <= 0 || amplitude > channelMs) {
                    amplitude = spell->EffectAmplitude[2];
                }

                gCastData.channelTickTimeMs = uint32_t(float(amplitude) *
                                                       durationReduction);  // the base tick time is usually on the first effect, scale it based on the duration reduction due to haste mechanics

                DEBUG_LOG("Original tick time " << amplitude << " scaled tick time "
                                                << gCastData.channelTickTimeMs);

                if (gCastData.channelTickTimeMs <= 0 || gCastData.channelTickTimeMs > channelMs) {
                    DEBUG_LOG("Invalid channel tick time for " << game::GetSpellName(spellId)
                                                               << ", defaulting to duration");
                    gCastData.channelTickTimeMs = channelMs;
                }

                gLastCastData.channelStartTimeMs = currentTimeMs;
            } else {
                DEBUG_LOG("Ignoring/resetting channeling for " << game::GetSpellName(spellId));
                ResetChannelingFlags();
            }
        } else {
            ResetChannelingFlags();
        }

        auto const spellChannelStartHandler = SpellChannelStartHandlerOriginal;
        auto ret = spellChannelStartHandler(opCode, packet);

        TriggerSpellChannelStartEvent(spellId, duration);

        return ret;
    }

    // this gets called on damage and when channel ends with the end time of the channel
    int __stdcall SpellChannelUpdateHandlerHook(uint32_t *opCode, CDataStore *packet) {
        auto const rpos = packet->m_read;

        uint32_t channelRemainingTime;
        packet->Get(channelRemainingTime);

        packet->m_read = rpos;

        TriggerSpellChannelUpdateEvent(gCastData.channelSpellId, channelRemainingTime);

        if (channelRemainingTime <= 0) {
            DEBUG_LOG("Channel done: " << game::GetSpellName(gCastData.channelSpellId)
                                       << " elapsed " << (GetTime() - gLastCastData.channelStartTimeMs)
                                       << " original duration " << gCastData.channelDuration);
            ResetChannelingFlags();
        } else {
            DEBUG_LOG("Channel update: " << game::GetSpellName(gCastData.channelSpellId) << " remaining "
                                         << channelRemainingTime);
            gCastData.channelEndMs = GetTime() + channelRemainingTime;
        }

        auto const spellChannelUpdateHandler = SpellChannelUpdateHandlerOriginal;
        return spellChannelUpdateHandler(opCode, packet);
    }

    const HookRegistration kHooks[] = {
        {Offsets::SpellChannelStartHandler, &SpellChannelStartHandlerHook, &SpellChannelStartHandlerOriginal},
        {Offsets::SpellChannelUpdateHandler, &SpellChannelUpdateHandlerHook, &SpellChannelUpdateHandlerOriginal},
    };
}
