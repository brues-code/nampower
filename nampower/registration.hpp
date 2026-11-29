#pragma once

#include "offsets.hpp"

#include <type_traits>

namespace Nampower {
    // A list that file-scope objects join as they are constructed, during static initialization and so before the
    // client calls Load. Head() is constant-initialized, so the order the files initialize in does not matter; the
    // order of the list is unspecified, and no entry may depend on another.
    template<typename Node>
    class AutoList {
    public:
        AutoList(const AutoList &) = delete;
        AutoList &operator=(const AutoList &) = delete;

        static const Node *&Head() {
            static const Node *head = nullptr;
            return head;
        }

        const Node *Next() const { return next; }

    protected:
        AutoList() : next(Head()) { Head() = static_cast<const Node *>(this); }

    private:
        const Node *next;
    };

    // A hook on the client function at target, which InstallRegisteredHooks creates. FuncT is deduced from both the
    // hook and the variable that receives the original, so a hook whose signature or calling convention differs from
    // its target's typedef does not compile.
    class HookRegistration : public AutoList<HookRegistration> {
    public:
        template<typename FuncT>
        HookRegistration(Offsets target, FuncT hook, FuncT *original)
            : target(target), hook(reinterpret_cast<void *>(hook)), original(reinterpret_cast<void **>(original)) {
            static_assert(std::is_function<std::remove_pointer_t<FuncT>>::value, "a hook must be a function");
        }

        Offsets target;
        void *hook;
        void **original;
    };

    enum class LuaScope { Game, Glue, GameAndGlue };

    // A Lua function that RegisterLuaFunctions adds to the client's global environment of scope: the in-game one
    // (rebuilt on every /reload) or the login screen's.
    class LuaFunctionRegistration : public AutoList<LuaFunctionRegistration> {
    public:
        template<typename FuncT>
        LuaFunctionRegistration(const char *name, FuncT function, LuaScope scope = LuaScope::Game)
            : name(name), function(reinterpret_cast<uintptr_t *>(function)), scope(scope) {
            static_assert(std::is_function<std::remove_pointer_t<FuncT>>::value, "a Lua function must be a function");
        }

        const char *name;
        uintptr_t *function;
        LuaScope scope;
    };

    // Creates the hook and queues it for MH_ApplyQueued; logs and returns false on failure.
    bool QueueHook(Offsets target, void *hook, void **original);

    template<typename FuncT>
    bool QueueHook(Offsets target, FuncT hook, FuncT *original) {
        static_assert(std::is_function<std::remove_pointer_t<FuncT>>::value, "a hook must be a function");
        return QueueHook(target, reinterpret_cast<void *>(hook), reinterpret_cast<void **>(original));
    }

    // Queues every HookRegistration; false when one fails.
    bool QueueRegisteredHooks();

    // Registers every LuaFunctionRegistration that belongs in scope (Game or Glue).
    void RegisterLuaFunctions(LuaScope scope);
}
