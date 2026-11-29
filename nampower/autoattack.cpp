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

namespace Nampower {
    AttackRoundInfo_ReadPacketT AttackRoundInfo_ReadPacketOriginal = nullptr;

    void TriggerAutoAttackEvent(uint64_t attackerGuid, uint64_t targetGuid, uint32_t totalDamage,
                                uint32_t hitInfo, uint32_t victimState, uint8_t subDamageCount,
                                uint32_t blockedAmount, uint32_t totalAbsorb, uint32_t totalResist) {

        auto const activePlayerGuid = game::ClntObjMgrGetActivePlayerGuid();
        auto eventToTrigger = CustomEvent::AUTO_ATTACK_OTHER;
        if (attackerGuid == activePlayerGuid) {
            eventToTrigger = CustomEvent::AUTO_ATTACK_SELF;
        }

        GuidString const attackerGuidStr{attackerGuid};
        GuidString const targetGuidStr{targetGuid};

        FireCustomEvent(
            eventToTrigger,
            "%s%s%d%d%d%d%d%d%d",
            attackerGuidStr.c_str(),
            targetGuidStr.c_str(),
            totalDamage,
            hitInfo,
            victimState,
            static_cast<uint32_t>(subDamageCount),
            blockedAmount,
            totalAbsorb,
            totalResist);

    }

    void __fastcall AttackRoundInfo_ReadPacketHook(void *thisptr, void *dummy_edx,
                                        CDataStore *param_2) {
        auto const attackRoundInfoReadPacket = AttackRoundInfo_ReadPacketOriginal;
        if (CustomEventHasListeners(CustomEvent::AUTO_ATTACK_SELF) ||
            CustomEventHasListeners(CustomEvent::AUTO_ATTACK_OTHER)) {
            // Save the read position to restore it later
            auto const rpos = param_2->m_read;

            // Parse the packet data
            uint32_t hitInfo;
            param_2->Get(hitInfo);

            uint64_t attackerGuid;
            param_2->GetPackedGuid(attackerGuid);

            uint64_t targetGuid;
            param_2->GetPackedGuid(targetGuid);

            uint32_t totalDamage;
            param_2->Get(totalDamage);

            uint8_t subDamageCount;
            param_2->Get(subDamageCount);

            uint32_t totalAbsorb = 0;
            uint32_t totalResist = 0;

            // each sub damage is school, coefficient, damage, absorb and resist; the client reads all of them, so
            // the fields after them are read from the right place
            for (uint8_t i = 0; i < subDamageCount; i++) {
                uint32_t school = 0, damage = 0, absorb = 0;
                int32_t resist = 0;
                float coefficient = 0;
                param_2->Get(school);
                param_2->Get(coefficient);
                param_2->Get(damage);
                param_2->Get(absorb);
                param_2->Get(resist);

                totalAbsorb += absorb;
                totalResist += resist;
            }

            uint32_t victimState;
            param_2->Get(victimState);

            uint32_t unused1;
            param_2->Get(unused1);

            uint32_t unused2;
            param_2->Get(unused2);

            uint32_t blockedAmount;
            param_2->Get(blockedAmount);

            // Reset read pointer for the original function
            param_2->m_read = rpos;

            // Trigger auto attack event
            TriggerAutoAttackEvent(attackerGuid, targetGuid, totalDamage, hitInfo, victimState,
                                   subDamageCount, blockedAmount, totalAbsorb, totalResist);
        }

        // Call original function
        attackRoundInfoReadPacket(thisptr, dummy_edx, param_2);
    }

    const HookRegistration kHooks[] = {
        {Offsets::AttackRoundInfo_ReadPacket, &AttackRoundInfo_ReadPacketHook, &AttackRoundInfo_ReadPacketOriginal},
    };
}
