#pragma once

#include "offsets.hpp"

#include <cstdint>
#include <type_traits>

namespace Nampower {
    // nampower's own events. Each takes a free slot in the client's event table at runtime instead of a fixed id,
    // so it cannot collide with an id the client signals by number or that another DLL writes.
#define NAMPOWER_CUSTOM_EVENTS(X) \
    X(SPELL_QUEUE_EVENT) \
    X(SPELL_CAST_EVENT) \
    X(SPELL_DAMAGE_EVENT_SELF) \
    X(SPELL_DAMAGE_EVENT_OTHER) \
    X(DEBUFF_ADDED_SELF) \
    X(DEBUFF_REMOVED_SELF) \
    X(DEBUFF_ADDED_OTHER) \
    X(DEBUFF_REMOVED_OTHER) \
    X(BUFF_ADDED_SELF) \
    X(BUFF_REMOVED_SELF) \
    X(BUFF_ADDED_OTHER) \
    X(BUFF_REMOVED_OTHER) \
    X(UNIT_DIED) \
    X(AURA_CAST_ON_SELF) \
    X(AURA_CAST_ON_OTHER) \
    X(AUTO_ATTACK_SELF) \
    X(AUTO_ATTACK_OTHER) \
    X(SPELL_START_SELF) \
    X(SPELL_START_OTHER) \
    X(SPELL_GO_SELF) \
    X(SPELL_GO_OTHER) \
    X(SPELL_FAILED_SELF) \
    X(SPELL_FAILED_OTHER) \
    X(SPELL_DELAYED_SELF) \
    X(SPELL_DELAYED_OTHER) \
    X(SPELL_CHANNEL_START) \
    X(SPELL_CHANNEL_UPDATE) \
    X(SPELL_HEAL_BY_SELF) \
    X(SPELL_HEAL_BY_OTHER) \
    X(SPELL_HEAL_ON_SELF) \
    X(SPELL_ENERGIZE_BY_SELF) \
    X(SPELL_ENERGIZE_BY_OTHER) \
    X(SPELL_ENERGIZE_ON_SELF) \
    X(BUFF_UPDATE_DURATION_SELF) \
    X(DEBUFF_UPDATE_DURATION_SELF) \
    X(SPELL_MISS_SELF) \
    X(SPELL_MISS_OTHER) \
    X(UNIT_COMBAT_GUID) \
    X(UNIT_NAME_UPDATE_GUID) \
    X(UNIT_PORTRAIT_UPDATE_GUID) \
    X(UNIT_MODEL_CHANGED_GUID) \
    X(UNIT_INVENTORY_CHANGED_GUID) \
    X(UNIT_PET_GUID) \
    X(UNIT_HEALTH_GUID) \
    X(UNIT_MANA_GUID) \
    X(UNIT_RAGE_GUID) \
    X(UNIT_ENERGY_GUID) \
    X(UNIT_FLAGS_GUID) \
    X(UNIT_AURA_GUID) \
    X(UNIT_DYNAMIC_FLAGS_GUID) \
    X(PLAYER_GUILD_UPDATE_GUID) \
    X(KEY_DOWN) \
    X(KEY_UP) \
    X(ENVIRONMENTAL_DMG_SELF) \
    X(ENVIRONMENTAL_DMG_OTHER) \
    X(DAMAGE_SHIELD_SELF) \
    X(DAMAGE_SHIELD_OTHER) \
    X(SPELL_DISPEL_BY_SELF) \
    X(SPELL_DISPEL_BY_OTHER)

    enum class CustomEvent : uint32_t {
#define NAMPOWER_CUSTOM_EVENT_ENUM(name) name,
        NAMPOWER_CUSTOM_EVENTS(NAMPOWER_CUSTOM_EVENT_ENUM)
#undef NAMPOWER_CUSTOM_EVENT_ENUM
        Count
    };

    // The event's slot in the current event table, or -1 while it has none
    int CustomEventSlot(CustomEvent event);

    // True when at least one frame is registered for the event
    bool CustomEventHasListeners(CustomEvent event);

    // Called whenever the client installs an event table: the slots belonged to the previous table
    void ForgetCustomEventSlots();

    // Called before a frame registers for an event, so the client finds nampower's event names
    void ClaimCustomEventSlots();

    // An argument the client's printf-style formatting reads as one value: a pointer (%s), an integer of up to
    // 32 bits (%d) or a floating point number (%f, passed as a double). A 64-bit integer would shift every later
    // argument.
    template<typename... Args>
    struct AreEventArgs : std::true_type {};

    template<typename T, typename... Rest>
    struct AreEventArgs<T, Rest...> : std::integral_constant<bool,
        (std::is_pointer<T>::value || std::is_floating_point<T>::value ||
         ((std::is_integral<T>::value || std::is_enum<T>::value) && sizeof(T) <= 4)) &&
        AreEventArgs<Rest...>::value> {};

    // self when guid is the active player's, else other
    CustomEvent SelfOrOther(uint64_t guid, CustomEvent self, CustomEvent other);

    // Signals the event with printf-style arguments (%d, %s, %f), or does nothing while it has no slot
    template<typename... Args>
    void FireCustomEvent(CustomEvent event, const char *format, Args... args) {
        static_assert(AreEventArgs<Args...>::value, "event arguments must be pointers, 32-bit integers or floats");

        auto const slot = CustomEventSlot(event);
        if (slot < 0) {
            return;
        }

        using SignalEventT = int (__cdecl *)(int, const char *, ...);
        reinterpret_cast<SignalEventT>(Offsets::SignalEventParam)(slot, format, args...);
    }
}
