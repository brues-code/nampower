#include "party_member_fields.hpp"

namespace Nampower {
    static const FieldDescriptor cgPartyMemberFields[] = {
        {"guid",      offsetof(game::CGPartyMemberInfo, guid),      FieldType::GUID},
        {"status",    offsetof(game::CGPartyMemberInfo, status),    FieldType::UINT8},
        {"powerType", offsetof(game::CGPartyMemberInfo, powerType), FieldType::UINT8},
        {"health",    offsetof(game::CGPartyMemberInfo, health),    FieldType::UINT16},
        {"maxHealth", offsetof(game::CGPartyMemberInfo, maxHealth), FieldType::UINT16},
        {"power",     offsetof(game::CGPartyMemberInfo, power),     FieldType::UINT16},
        {"maxPower",  offsetof(game::CGPartyMemberInfo, maxPower),  FieldType::UINT16},
        {"level",     offsetof(game::CGPartyMemberInfo, level),     FieldType::UINT16},
        {"zoneId",    offsetof(game::CGPartyMemberInfo, zoneId),    FieldType::UINT16},
        {"posX",      offsetof(game::CGPartyMemberInfo, posX),      FieldType::UINT16},
        {"posY",      offsetof(game::CGPartyMemberInfo, posY),      FieldType::UINT16},
    };

    static const ArrayFieldDescriptor cgPartyMemberArrayFields[] = {
        {"aura", offsetof(game::CGPartyMemberInfo, aura), FieldType::UINT16, 48},
    };

    static const FieldDescriptor cgPartyMemberPetFields[] = {
        {"guid",      offsetof(game::CGPartyMemberPetInfo, guid),      FieldType::GUID},
        {"name",      offsetof(game::CGPartyMemberPetInfo, name),      FieldType::INLINE_STRING},
        {"powerType", offsetof(game::CGPartyMemberPetInfo, powerType), FieldType::UINT8},
        {"displayId", offsetof(game::CGPartyMemberPetInfo, displayId), FieldType::UINT16},
        {"health",    offsetof(game::CGPartyMemberPetInfo, health),    FieldType::UINT16},
        {"maxHealth", offsetof(game::CGPartyMemberPetInfo, maxHealth), FieldType::UINT16},
        {"power",     offsetof(game::CGPartyMemberPetInfo, power),     FieldType::UINT16},
        {"maxPower",  offsetof(game::CGPartyMemberPetInfo, maxPower),  FieldType::UINT16},
    };

    static const ArrayFieldDescriptor cgPartyMemberPetArrayFields[] = {
        {"aura", offsetof(game::CGPartyMemberPetInfo, aura), FieldType::UINT16, 48},
    };

    const FieldSet partyMemberFieldSet = MakeFieldSet(cgPartyMemberFields, cgPartyMemberArrayFields);
    const FieldSet partyMemberPetFieldSet = MakeFieldSet(cgPartyMemberPetFields, cgPartyMemberPetArrayFields);
}
