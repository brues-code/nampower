//
// Created by pmacc on 9/29/2024.
//

#pragma once

#include <cstdint>
#include <fstream>

namespace Nampower {
    extern std::ofstream debugLogFile;

    extern uint32_t gStartTime;
    uint32_t GetTime();

    // the time from nowMs to endMs, or 0 once endMs has passed
    inline uint32_t RemainingMs(uint32_t endMs, uint32_t nowMs) {
        return endMs > nowMs ? endMs - nowMs : 0;
    }

    // Writes "[DEBUG]<local time>: " to the debug log.
    void WriteLogPrefix();

    // Writes the lines DEBUG_LOG buffered. UIRenderRootHook calls it once a frame, so a frame's lines cost one write,
    // and so does any path that is about to stop for the user (an error message box).
    void FlushLog();
}

#define DEBUG_LOG(msg) do { ::Nampower::WriteLogPrefix(); ::Nampower::debugLogFile << msg << '\n'; } while (0)
