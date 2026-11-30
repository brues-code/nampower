#include "custom_events.hpp"
#include "game.hpp"
#include "logging.hpp"

namespace Nampower {
    namespace {
        const char *const kEventNames[] = {
#define NAMPOWER_CUSTOM_EVENT_NAME(name) #name,
            NAMPOWER_CUSTOM_EVENTS(NAMPOWER_CUSTOM_EVENT_NAME)
#undef NAMPOWER_CUSTOM_EVENT_NAME
        };
        constexpr auto kEventCount = static_cast<uint32_t>(CustomEvent::Count);
        static_assert(sizeof(kEventNames) / sizeof(kEventNames[0]) == kEventCount, "one name per event");

        // The in-game table SetScriptEventTable installs has 0x225 names; the glue table has 26. nampower and
        // SuperWoW raise the record count to 700 (Framescript_SetEventCountHook). Claiming only past the
        // in-game names keeps out of the glue band and chat id 540, which the client signals by number although
        // they have no name, and out of the free slots below 0x225, which ClassicAPI claims.
        constexpr int kInGameEventNameCount = 0x225;

        constexpr int kEventRecordSize = 0x10;

        int gSlots[kEventCount];
        bool gClaimed = false;

        const char **EventName(uintptr_t table, int slot) {
            return reinterpret_cast<const char **>(table + slot * kEventRecordSize);
        }
    }

    int CustomEventSlot(CustomEvent event) {
        return gClaimed ? gSlots[static_cast<uint32_t>(event)] : -1;
    }

    bool CustomEventHasListeners(CustomEvent event) {
        auto const slot = CustomEventSlot(event);
        return slot >= 0 && game::EventHasListeners(static_cast<uint32_t>(slot));
    }

    void ForgetCustomEventSlots() {
        gClaimed = false;
    }

    // Runs at the first event registration of each in-game table. Every DLL that writes fixed slots (SuperWoW's
    // 600-602) does so while the table is installed, before any frame can register, so only free slots are taken.
    void ClaimCustomEventSlots() {
        if (gClaimed) {
            return;
        }

        auto const table = *reinterpret_cast<uintptr_t *>(Offsets::Framescript_EventObject_Data);
        auto const count = *reinterpret_cast<int *>(Offsets::Framescript_EventObject_Count);
        if (table == 0 || count < kInGameEventNameCount) {
            return; // the glue table, or the in-game table is not installed yet
        }

        auto const SStrDupA = reinterpret_cast<char *(__stdcall *)(const char *, const char *, int)>(
            Offsets::SStrDupA);

        int slot = kInGameEventNameCount;
        for (uint32_t i = 0; i < kEventCount; ++i, ++slot) {
            while (slot < count && *EventName(table, slot) != nullptr) {
                ++slot;
            }

            if (slot >= count) {
                DEBUG_LOG("Event table full at " << count << " slots, " << kEventNames[i]
                    << " and later events have no slot");
                for (; i < kEventCount; ++i) {
                    gSlots[i] = -1;
                }
                break;
            }

            // the client frees event names with the Storm allocator when it replaces the table
            *EventName(table, slot) = SStrDupA(kEventNames[i], __FILE__, __LINE__);
            gSlots[i] = slot;
        }

        gClaimed = true;
        DEBUG_LOG("Claimed event slots " << gSlots[0] << " to " << gSlots[kEventCount - 1] << " for "
            << kEventCount << " custom events");
    }

    CustomEvent SelfOrOther(uint64_t guid, CustomEvent self, CustomEvent other) {
        return guid == game::ClntObjMgrGetActivePlayerGuid() ? self : other;
    }
}
