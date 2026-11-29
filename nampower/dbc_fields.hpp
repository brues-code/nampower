//
// Created by pmacc on 1/8/2025.
//

#pragma once

#include "helper.hpp"
#include "main.hpp"
#include "lua_refs.hpp"
#include <unordered_map>
#include <string>
#include <cstddef>

namespace Nampower {
    // Field type enumeration
    enum class FieldType {
        INT32,
        UINT32,
        FLOAT,
        STRING,
        UINT64, // pushed as a number
        GUID,   // a uint64 pushed as a GUID string
        UINT8,
        UINT16,
        INLINE_STRING  // inline char array (not a pointer)
    };

    // Field descriptor for simple fields
    struct FieldDescriptor {
        const char* name;
        size_t offset;
        FieldType type;
    };

    // Field descriptor for array fields
    struct ArrayFieldDescriptor {
        const char* name;
        size_t offset;
        FieldType type;
        size_t count;
    };

    // ItemStats_C field descriptors
    extern const FieldDescriptor itemStatsFields[];
    extern const size_t itemStatsFieldsCount;
    extern const ArrayFieldDescriptor itemStatsArrayFields[];
    extern const size_t itemStatsArrayFieldsCount;

    // SpellRec field descriptors
    extern const FieldDescriptor spellRecFields[];
    extern const size_t spellRecFieldsCount;
    extern const ArrayFieldDescriptor spellRecArrayFields[];
    extern const size_t spellRecArrayFieldsCount;

    // Hash tables for O(1) field lookups
    extern std::unordered_map<std::string, size_t> itemStatsFieldMap;
    extern std::unordered_map<std::string, size_t> itemStatsArrayFieldMap;
    extern std::unordered_map<std::string, size_t> spellRecFieldMap;
    extern std::unordered_map<std::string, size_t> spellRecArrayFieldMap;

    // Initialize field maps (call once before using field lookups)
    void InitializeFieldMaps();

    // Pushes element index of the field at fieldPtr to Lua
    void PushFieldValue(uintptr_t *luaState, const char *fieldPtr, FieldType type, size_t index = 0);

    // Sets keys 1 to field.count of the table on top of the stack to the array's elements
    void FillArrayTable(uintptr_t *luaState, const char *fieldPtr, const ArrayFieldDescriptor &field);

    // Sets each field of the table on top of the stack to the object's value
    template<typename T>
    void PushFieldsToLua(uintptr_t *luaState, const T *obj, const FieldDescriptor *fields, size_t fieldCount) {
        for (size_t i = 0; i < fieldCount; ++i) {
            lua_pushstring(luaState, const_cast<char *>(fields[i].name));
            PushFieldValue(luaState, reinterpret_cast<const char *>(obj) + fields[i].offset, fields[i].type);
            lua_settable(luaState, -3);
        }
    }

    // Sets each array field of the table on top of the stack to a table of the object's elements: a new table,
    // or with refMap the field's reusable one
    template<typename T>
    void PushArrayFieldsToLua(uintptr_t *luaState, const T *obj, const ArrayFieldDescriptor *fields, size_t fieldCount,
                              std::unordered_map<std::string, int> *refMap = nullptr) {
        for (size_t i = 0; i < fieldCount; ++i) {
            lua_pushstring(luaState, const_cast<char *>(fields[i].name));
            if (refMap) {
                GetTableRef(luaState, (*refMap)[fields[i].name]);
            } else {
                lua_newtable(luaState);
            }
            FillArrayTable(luaState, reinterpret_cast<const char *>(obj) + fields[i].offset, fields[i]);
            lua_settable(luaState, -3);
        }
    }
}
