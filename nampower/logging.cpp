#include "logging.hpp"

#include <cstdio>
#include <windows.h>

namespace Nampower {
    std::ofstream debugLogFile;
    uint32_t gStartTime;

    void WriteLogPrefix() {
        SYSTEMTIME now;
        GetLocalTime(&now);

        char prefix[40];
        std::snprintf(prefix, sizeof(prefix), "[DEBUG]%04u-%02u-%02u %02u:%02u:%02u.%03u: ", now.wYear, now.wMonth,
                      now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
        debugLogFile << prefix;
    }

    void FlushLog() {
        debugLogFile.flush();
    }
}
