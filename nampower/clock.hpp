#pragma once

#include <cstdint>

#include "offsets.hpp"

// The client's millisecond clock, OsGetAsyncTimeMs: every client timestamp (cooldown starts, aura expiries) is on it,
// and Lua's GetTime() is it in seconds. It counts from boot as an unsigned 32-bit value, so it passes 2^31 after about
// 24.9 days of uptime and wraps to 0 after about 49.7.
//
// So times are compared only through the helpers here, never with < or > on two raw times, which inverts after a
// wrap. They take the signed difference: both times wrap together, so it is right for any interval under 2^31 ms.
// A time of 0 is none (no cast, no deadline); the helpers treat it as already reached.
namespace Nampower {
    inline uint32_t GetTime() {
        using OsGetAsyncTimeMsT = uint32_t (__cdecl *)();
        return reinterpret_cast<OsGetAsyncTimeMsT>(Offsets::OsGetAsyncTimeMs)();
    }

    // whether nowMs is at or past deadlineMs; true for no deadline
    inline bool Reached(uint32_t deadlineMs, uint32_t nowMs) {
        return deadlineMs == 0 || static_cast<int32_t>(nowMs - deadlineMs) >= 0;
    }

    // the time from nowMs to endMs, or 0 once endMs is reached
    inline uint32_t RemainingMs(uint32_t endMs, uint32_t nowMs) {
        return Reached(endMs, nowMs) ? 0 : endMs - nowMs;
    }

    // the later of two times, either of which may be none
    inline uint32_t LaterMs(uint32_t aMs, uint32_t bMs) {
        if (aMs == 0 || bMs == 0) {
            return aMs ? aMs : bMs;
        }
        return static_cast<int32_t>(aMs - bMs) >= 0 ? aMs : bMs;
    }
}
