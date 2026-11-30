#include "registration.hpp"
#include "logging.hpp"
#include "main.hpp"

#include <MinHook.h>

namespace Nampower {
    using FrameScript_RegisterFunctionT = void (__fastcall *)(char *name, uintptr_t *func);

    bool QueueHook(Offsets target, void *hook, void **original) {
        auto const address = reinterpret_cast<LPVOID>(static_cast<uintptr_t>(target));

        auto status = MH_CreateHook(address, hook, original);
        if (status == MH_OK) {
            status = MH_QueueEnableHook(address);
        }

        if (status != MH_OK) {
            DEBUG_LOG("Failed to hook 0x" << std::hex << static_cast<uint32_t>(target) << std::dec << ": "
                << MH_StatusToString(status));
            return false;
        }
        return true;
    }

    bool QueueRegisteredHooks() {
        for (auto *hook = HookRegistration::Head(); hook; hook = hook->Next()) {
            if (!QueueHook(hook->target, hook->hook, hook->original)) {
                return false;
            }
        }
        return true;
    }

    void RegisterLuaFunctions(LuaScope scope) {
        auto const registerFunction = reinterpret_cast<FrameScript_RegisterFunctionT>(
            Offsets::FrameScript_RegisterFunction);

        for (auto *function = LuaFunctionRegistration::Head(); function; function = function->Next()) {
            if (function->scope == scope || function->scope == LuaScope::GameAndGlue) {
                // the client copies the name
                registerFunction(const_cast<char *>(function->name), reinterpret_cast<uintptr_t *>(function->function));
            }
        }
    }
}
