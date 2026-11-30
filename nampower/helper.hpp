//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "game.hpp"
#include "main.hpp"

namespace Nampower {
    using lua_gettopT = int (__fastcall *)(uintptr_t *);
    using lua_typeT = int (__fastcall *)(uintptr_t *, int);
    using lua_tobooleanT = int (__fastcall *)(uintptr_t *, int);
    using lua_isstringT = bool (__fastcall *)(uintptr_t *, int);
    using lua_isnumberT = bool (__fastcall *)(uintptr_t *, int);
    using lua_tostringT = char *(__fastcall *)(uintptr_t *, int);
    using lua_tonumberT = double (__fastcall *)(uintptr_t *, int);
    using lua_pushnumberT = void (__fastcall *)(uintptr_t *, double);
    using lua_pushstringT = void (__fastcall *)(uintptr_t *, const char *);
    using lua_pushlstringT = void (__fastcall *)(uintptr_t *, const char *, uint32_t);
    using lua_strlenT = uint32_t (__fastcall *)(uintptr_t *, int);
    using lua_pushnilT = void (__fastcall *)(uintptr_t *);
    // raises a formatted message (printf style) and never returns: the error unwinds to the enclosing protected
    // call, past C++ destructors
    using luaL_errorT = void (__cdecl *)(uintptr_t *, const char *, ...);
    using lua_settopT = void (__fastcall *)(uintptr_t *, int);
    using lua_newtableT = void (__fastcall *)(uintptr_t *);
    using lua_settableT = void (__fastcall *)(uintptr_t *, int);
    using luaL_refT = int (__fastcall *)(uintptr_t *, int);
    using lua_touserdataT = void *(__fastcall *)(uintptr_t *, int);
    using lua_rawgetiT = void (__fastcall *)(uintptr_t *, int, int);

    // Lua function pointers
    extern luaL_errorT luaL_error;
    extern lua_gettopT lua_gettop;
    extern lua_settopT lua_settop;
    extern lua_typeT lua_type;
    extern lua_tobooleanT lua_toboolean;
    extern lua_isstringT lua_isstring;
    extern lua_isnumberT lua_isnumber;
    extern lua_tostringT lua_tostring;
    extern lua_tonumberT lua_tonumber;
    extern lua_pushnumberT lua_pushnumber;
    extern lua_pushstringT lua_pushstring;
    extern lua_pushlstringT lua_pushlstring;
    extern lua_strlenT lua_strlen;
    extern lua_pushnilT lua_pushnil;
    extern lua_newtableT lua_newtable;
    extern lua_settableT lua_settable;
    extern luaL_refT luaL_ref;
    extern lua_touserdataT lua_touserdata;
    extern lua_rawgetiT lua_rawgeti;

    // Lua 5.0 constants
    constexpr int LUA_REFNIL = -2;
    constexpr int LUA_TNIL = 0;
    constexpr int LUA_TSTRING = 4;
    constexpr int LUA_TTABLE = 5;

    // the spellbook's slots, of each book type
    constexpr uint32_t kSpellBookSlots = 1024;

    // the slot of the spell called spellName, with its book type in *spellType; -1 when the player has none
    int32_t GetSpellSlotAndTypeForName(const char *spellName, uint32_t *spellType);

    uint32_t GetSpellIdFromSpellName(const char *spellName);

    // The spell a Lua argument names: an id, or the name of a spell in the player's spellbook. Raises a Lua error
    // naming functionName and returns 0 for a zero id, a name the spellbook lacks or another argument.
    uint32_t GetSpellIdFromLuaParam(uintptr_t *luaState, int paramIndex, const char *functionName);

    // the spell in a slot of the player (bookType 0) or pet (1) spellbook, or 0
    uint32_t SpellIdAtSlot(uint32_t slot, uint32_t bookType);

    // the spellbook slot that holds spellId, or -1
    int32_t ConvertSpellIdToSpellSlot(uint32_t spellId, uint32_t bookType);


    bool SpellIsOnGcd(const game::SpellRec *spell);

    bool SpellIsChanneling(const game::SpellRec *spell);

    bool SpellIsTargeting(const game::SpellRec *spell);

    bool SpellIsOnSwing(const game::SpellRec *spell);

    bool SpellIsAutoRepeat(const game::SpellRec *spell);

    bool SpellIsAttackTradeskillOrEnchant(const game::SpellRec *spell);

    bool SpellIsMounting(const game::SpellRec *spell);

    bool IsTargetingTerrainSpell();

    // the spell's GCD: its running cooldown capped at the GCD, since a spell an item casts reports the item's
    // cooldown; 0 off the GCD
    uint32_t GetGcdForSpell(uint32_t spellId);

    uint32_t GetRemainingCooldownForSpell(uint32_t spellId);

    bool IsSpellOnCooldown(uint32_t spellId);

    // A GUID as "0x" and 16 hex digits, formatted on the stack
    class GuidString {
    public:
        explicit GuidString(uint64_t guid);
        const char *c_str() const { return text_; }

    private:
        char text_[19];
    };

    void PushGuidString(uintptr_t *luaState, uint64_t guid);
    bool IsReadableMemory(const void *ptr, size_t size);
    bool SafeReadMemory(const void *address, void *out, size_t size);

    template <typename T>
    inline bool SafeRead(const void *address, T &out) {
        return SafeReadMemory(address, &out, sizeof(T));
    }

    // The unit a string argument names, a unit token or a GUID string; 0 for any other argument. A GUID as a Lua
    // number would lose its low bits, so numbers are not GUIDs.
    uint64_t GetUnitGuidFromLuaParam(uintptr_t *luaState, int paramIndex);

    uint64_t GetUnitGuidFromString(const char *unitToken);

    float GetNameplateDistance();
    void SetNameplateDistance(float distance);

    float GetChatBubbleDistance();
    void SetChatBubbleDistance(float distance);

    // The number at a Lua argument truncated toward zero, as the client's __ftol reads one; 0 for a value the type
    // cannot hold, a non-number included
    uint32_t LuaToUInt32(uintptr_t *luaState, int paramIndex);
    int32_t LuaToInt32(uintptr_t *luaState, int paramIndex);

    // Whether an optional flag argument is set: a nonzero number, or any other value but nil and false
    bool LuaFlagArg(uintptr_t *luaState, int paramIndex);

    // Pushes a truth value as the client's own Lua functions answer one: 1 for true, nil for false
    inline void PushLuaBool(uintptr_t *luaState, bool value) {
        if (value) {
            lua_pushnumber(luaState, 1);
        } else {
            lua_pushnil(luaState);
        }
    }

    // Lua table helper functions
    // sets key of the table on top of the stack to a number
    inline void PushTableValue(uintptr_t *luaState, const char *key, double value) {
        lua_pushstring(luaState, key);
        lua_pushnumber(luaState, value);
        lua_settable(luaState, -3);
    }

    inline void PushTableValue(uintptr_t *luaState, const char *key, uint32_t value) {
        PushTableValue(luaState, key, static_cast<double>(value));
    }

    inline void PushTableValue(uintptr_t *luaState, const char *key, int32_t value) {
        PushTableValue(luaState, key, static_cast<double>(value));
    }

    inline void PushTableValue(uintptr_t *luaState, const char *key, uint64_t value) {
        PushTableValue(luaState, key, static_cast<double>(value));
    }

    inline void PushTableNil(uintptr_t *luaState, const char *key) {
        lua_pushstring(luaState, key);
        lua_pushnil(luaState);
        lua_settable(luaState, -3);
    }

    // sets key of the table on top of the stack to 1 for true and nil for false
    inline void PushTableBool(uintptr_t *luaState, const char *key, bool value) {
        lua_pushstring(luaState, key);
        PushLuaBool(luaState, value);
        lua_settable(luaState, -3);
    }

    inline void PushTableValue(uintptr_t *luaState, const char *key, const char *value) {
        lua_pushstring(luaState, key);
        lua_pushstring(luaState, value);
        lua_settable(luaState, -3);
    }
}
