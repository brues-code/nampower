//
// Created for autoattack hook
//

#include "custom_events.hpp"
#include "game.hpp"
#include "main.hpp"
#include "cdatastore.hpp"
#include "helper.hpp"
#include "offsets.hpp"
#include "logging.hpp"
#include "registration.hpp"

#include <cstddef>

namespace Nampower {
    using AttackRoundInfo_ReadPacketT = void (__fastcall *)(void *thisptr, void *dummy_edx, CDataStore *param_2);

    AttackRoundInfo_ReadPacketT AttackRoundInfo_ReadPacketOriginal = nullptr;

    namespace {
        // The swing record SMSG_ATTACKERSTATEUPDATE is read into (ReadAttackerState 0x625C60). The handler clears it
        // first with every school -1, so the parts the message carried are those with a school.
        struct AttackerState {
            uint64_t attackerGuid;
            uint64_t victimGuid;
            uint32_t hitInfo;
            uint32_t totalDamage;
            int32_t school[5];
            uint8_t unk2C[0x28]; // the hit info 0x1 extras
            float coefficient[5];
            uint32_t damage[5];
            uint32_t absorb[5];
            int32_t resist[5];
            uint32_t victimState; // 5 for a block that left no damage
            uint32_t unkA8;
            uint32_t unkAC;
            uint32_t blocked;
        };
        static_assert(offsetof(AttackerState, school) == 0x18, "AttackerState::school");
        static_assert(offsetof(AttackerState, coefficient) == 0x54, "AttackerState::coefficient");
        static_assert(offsetof(AttackerState, absorb) == 0x7C, "AttackerState::absorb");
        static_assert(offsetof(AttackerState, resist) == 0x90, "AttackerState::resist");
        static_assert(offsetof(AttackerState, victimState) == 0xA4, "AttackerState::victimState");
        static_assert(offsetof(AttackerState, blocked) == 0xB0, "AttackerState::blocked");

        void TriggerAutoAttackEvent(const AttackerState &swing) {
            uint32_t partCount = 0;
            uint32_t totalAbsorb = 0;
            uint32_t totalResist = 0;
            for (; partCount < 5 && swing.school[partCount] != -1; ++partCount) {
                totalAbsorb += swing.absorb[partCount];
                totalResist += swing.resist[partCount];
            }

            GuidString const attackerGuidStr{swing.attackerGuid};
            GuidString const targetGuidStr{swing.victimGuid};

            FireCustomEvent(
                SelfOrOther(swing.attackerGuid, CustomEvent::AUTO_ATTACK_SELF, CustomEvent::AUTO_ATTACK_OTHER),
                attackerGuidStr.c_str(),
                targetGuidStr.c_str(),
                swing.totalDamage,
                swing.hitInfo,
                swing.victimState,
                partCount,
                swing.blocked,
                totalAbsorb,
                totalResist);
        }
    }

    void __fastcall AttackRoundInfo_ReadPacketHook(void *thisptr, void *dummy_edx, CDataStore *packet) {
        AttackRoundInfo_ReadPacketOriginal(thisptr, dummy_edx, packet);

        if (CustomEventHasListeners(CustomEvent::AUTO_ATTACK_SELF) ||
            CustomEventHasListeners(CustomEvent::AUTO_ATTACK_OTHER)) {
            TriggerAutoAttackEvent(*static_cast<const AttackerState *>(thisptr));
        }
    }

    const HookRegistration kHooks[] = {
        {Offsets::AttackRoundInfo_ReadPacket, &AttackRoundInfo_ReadPacketHook, &AttackRoundInfo_ReadPacketOriginal},
    };
}
