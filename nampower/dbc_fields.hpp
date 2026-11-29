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
        INT16,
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

    // An object type's fields as Lua names them: the plain ones and the arrays
    struct FieldSet {
        const FieldDescriptor *fields;
        size_t fieldCount;
        const ArrayFieldDescriptor *arrayFields;
        size_t arrayFieldCount;
    };

    template<size_t FieldCount, size_t ArrayFieldCount>
    constexpr FieldSet MakeFieldSet(const FieldDescriptor (&fields)[FieldCount],
                                    const ArrayFieldDescriptor (&arrayFields)[ArrayFieldCount]) {
        return {fields, FieldCount, arrayFields, ArrayFieldCount};
    }

    // the reusable tables of array fields, by field name
    using ArrayFieldRefs = std::unordered_map<std::string, int>;

    extern const FieldSet itemStatsFieldSet;
    extern const FieldSet spellRecFieldSet;

    // Pushes element index of the field at fieldPtr to Lua
    void PushFieldValue(uintptr_t *luaState, const char *fieldPtr, FieldType type, size_t index = 0);

    // Sets keys 1 to field.count of the table on top of the stack to the array's elements
    void FillArrayTable(uintptr_t *luaState, const char *fieldPtr, const ArrayFieldDescriptor &field);

    // Sets each field of the table on top of the stack to obj's value, and each array field to a table of its
    // elements: a new table, or with arrayRefs the field's reusable one
    void PushAllFields(uintptr_t *luaState, const void *obj, const FieldSet &set, ArrayFieldRefs *arrayRefs);

    // Pushes obj's field called name: its value, or for an array field a table as PushAllFields sets. False,
    // pushing nothing, when set has no field of that name.
    bool PushFieldByName(uintptr_t *luaState, const void *obj, const FieldSet &set, const char *name,
                         ArrayFieldRefs *arrayRefs);
}
