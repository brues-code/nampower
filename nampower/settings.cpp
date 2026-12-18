#include "settings.hpp"
#include "helper.hpp"
#include "logging.hpp"
#include "main.hpp"
#include "offsets.hpp"

#include <cstdlib>
#include <string>

namespace Nampower {
    // CVar::Register (0x63DB90). The callback runs as fastcall(cvar, oldValue, newValue, callbackArg) and returns
    // nonzero to accept the value.
    using CVarCallbackT = int (__fastcall *)(void *cvar, const char *oldValue, const char *newValue, void *callbackArg);
    using CVarRegisterT = void *(__fastcall *)(const char *name, const char *help, uint32_t flags,
                                               const char *defaultValue, CVarCallbackT callback, int category,
                                               uint8_t scriptHidden, void *callbackArg);

    namespace {
        struct Setting {
            const char *name;
            std::string (*defaultValue)();
            void (*apply)(const char *value); // nullptr for a CVar read where it is used
        };

        // A setting stored in a UserSettings field: its default is the field's initializer
        template<typename T, T UserSettings::*Field>
        std::string FieldDefault() {
            return std::to_string(UserSettings{}.*Field);
        }

        template<typename T, T UserSettings::*Field>
        void ApplyToField(const char *value) {
            gUserSettings.*Field = static_cast<T>(atoi(value));
        }

#define NP_SETTING(name, field) \
        {name, &FieldDefault<decltype(UserSettings::field), &UserSettings::field>, \
         &ApplyToField<decltype(UserSettings::field), &UserSettings::field>}

        std::string Zero() { return "0"; }
        std::string One() { return "1"; }
        std::string Empty() { return ""; }

        void ApplyMinBufferTime(const char *value) {
            gUserSettings.minBufferTimeMs = static_cast<uint32_t>(atoi(value));
            gBufferTimeMs = gUserSettings.minBufferTimeMs;
        }

        // the distances default to the client's own values
        std::string NameplateDistanceDefault() { return std::to_string(GetNameplateDistance()); }

        void ApplyNameplateDistance(const char *value) {
            SetNameplateDistance(strtof(value, nullptr));
        }

        std::string ChatBubbleDistanceDefault() { return std::to_string(GetChatBubbleDistance()); }

        void ApplyChatBubbleDistance(const char *value) {
            gUserSettings.chatBubbleDistance = static_cast<uint32_t>(atoi(value));
            SetChatBubbleDistance(static_cast<float>(gUserSettings.chatBubbleDistance));
        }

        const Setting kSettings[] = {
            NP_SETTING("NP_QueueCastTimeSpells", queueCastTimeSpells),
            NP_SETTING("NP_QueueInstantSpells", queueInstantSpells),
            NP_SETTING("NP_QueueChannelingSpells", queueChannelingSpells),
            NP_SETTING("NP_QueueTargetingSpells", queueTargetingSpells),
            NP_SETTING("NP_QueueOnSwingSpells", queueOnSwingSpells),
            NP_SETTING("NP_QueueSpellsOnCooldown", queueSpellsOnCooldown),
            NP_SETTING("NP_InterruptChannelsOutsideQueueWindow", interruptChannelsOutsideQueueWindow),
            NP_SETTING("NP_RetryServerRejectedSpells", retryServerRejectedSpells),
            NP_SETTING("NP_QuickcastTargetingSpells", quickcastTargetingSpells),
            NP_SETTING("NP_ReplaceMatchingNonGcdCategory", replaceMatchingNonGcdCategory),
            NP_SETTING("NP_OptimizeBufferUsingPacketTimings", optimizeBufferUsingPacketTimings),
            NP_SETTING("NP_PreventRightClickTargetChange", preventRightClickTargetChange),
            NP_SETTING("NP_PreventRightClickPvPAttack", preventRightClickPvPAttack),
            NP_SETTING("NP_DoubleCastToEndChannelEarly", doubleCastToEndChannelEarly),
            NP_SETTING("NP_QuickcastOnDoubleCast", quickcastOnDoubleCast),
            NP_SETTING("NP_SpamProtectionEnabled", spamProtectionEnabled),
            NP_SETTING("NP_PreserveGreaterDemonAutocast", preserveGreaterDemonAutocast),
            NP_SETTING("NP_EnableUnitEventsGuid", enableUnitEventsGuid),
            NP_SETTING("NP_EnableUnitEventsGuidFiltering", enableUnitEventsGuidFiltering),
            NP_SETTING("NP_PreventMountingWhenBuffCapped", preventMountingWhenBuffCapped),
            NP_SETTING("NP_EnableEnhancedTooltips", enableEnhancedTooltips),
            NP_SETTING("NP_EnableLocalSetRaidTarget", enableLocalSetRaidTarget),

            {"NP_MinBufferTimeMs", &FieldDefault<uint32_t, &UserSettings::minBufferTimeMs>, &ApplyMinBufferTime},
            NP_SETTING("NP_NonGcdBufferTimeMs", nonGcdBufferTimeMs),
            NP_SETTING("NP_MaxBufferIncreaseMs", maxBufferIncreaseMs),
            NP_SETTING("NP_SpellQueueWindowMs", spellQueueWindowMs),
            NP_SETTING("NP_OnSwingBufferCooldownMs", onSwingBufferCooldownMs),
            NP_SETTING("NP_ChannelQueueWindowMs", channelQueueWindowMs),
            NP_SETTING("NP_TargetingQueueWindowMs", targetingQueueWindowMs),
            NP_SETTING("NP_CooldownQueueWindowMs", cooldownQueueWindowMs),
            NP_SETTING("NP_ChannelLatencyReductionPercentage", channelLatencyReductionPercentage),

            {"NP_NameplateDistance", &NameplateDistanceDefault, &ApplyNameplateDistance},
            {"NP_ChatBubbleDistance", &ChatBubbleDistanceDefault, &ApplyChatBubbleDistance},

            // read where they are used
            {"NP_ChatBubblesWhisper", &Zero, nullptr},
            {"NP_ChatBubblesRaid", &Zero, nullptr},
            {"NP_ChatBubblesBattleground", &Zero, nullptr},
            {"NP_FelguardAutocastData", &Empty, nullptr},
            {"NP_DoomguardAutocastData", &Empty, nullptr},
            {"NP_InfernalAutocastData", &Empty, nullptr},

            // no effect: each event fires while a frame is registered for it. Registered so that addons which still
            // call GetCVar or SetCVar on them do not raise an error.
            {"NP_EnableAuraCastEvents", &Zero, nullptr},
            {"NP_EnableAutoAttackEvents", &Zero, nullptr},
            {"NP_EnableSpellStartEvents", &Zero, nullptr},
            {"NP_EnableSpellGoEvents", &Zero, nullptr},
            {"NP_EnableSpellHealEvents", &Zero, nullptr},
            {"NP_EnableSpellEnergizeEvents", &Zero, nullptr},
            // no effect: the client fires its unit events for every unit token
            {"NP_EnableUnitEventsPet", &One, nullptr},
            {"NP_EnableUnitEventsParty", &One, nullptr},
            {"NP_EnableUnitEventsRaid", &One, nullptr},
            {"NP_EnableUnitEventsMouseover", &One, nullptr},
        };

#undef NP_SETTING

        // The client calls it with the new value before storing it, on every set and at registration
        // (CVar::Register 0x63DB90, CVar::Set 0x63DF50); returning 0 would reject the value.
        int __fastcall OnSettingChanged(void *, const char *, const char *value, void *arg) {
            auto const setting = static_cast<const Setting *>(arg);
            if (setting->apply && value) {
                setting->apply(value);
                DEBUG_LOG("Set " << setting->name << " to " << value);
            }
            return 1;
        }
    }

    void RegisterSettings() {
        DEBUG_LOG("Registering CVars");

        auto const registerCVar = reinterpret_cast<CVarRegisterT>(Offsets::RegisterCVar);
        for (auto const &setting : kSettings) {
            // the client copies the default text
            registerCVar(setting.name, nullptr, 0, setting.defaultValue().c_str(), &OnSettingChanged, 1, 0,
                         const_cast<Setting *>(&setting));
        }
    }
}
