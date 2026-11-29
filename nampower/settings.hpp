#pragma once

namespace Nampower {
    // Registers nampower's CVars with a change callback, so gUserSettings follows every change: the value saved in
    // Config.wtf (delivered at registration), Lua SetCVar and the console. Call it after the hooks are installed:
    // the client checks a callback's address (InvalidFunctionPtrCheck) before calling it.
    void RegisterSettings();
}
