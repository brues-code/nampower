#include "chat.hpp"

#include "logging.hpp"
#include "offsets.hpp"
#include "registration.hpp"

#include <cstdint>
#include <cstring>
#include <windows.h>

namespace Nampower {
    using CGUnit_C_AddChatBubbleT = void (__fastcall *)(uintptr_t *thisptr, void *dummy_edx, game::CHAT_COMMAND_ID chatType, char *msg);
    using CGChat_GetChatColorT = void (__fastcall *)(uint32_t *color, game::CHAT_COMMAND_ID chatType);
    using CGUnit_RemoveChatBubbleT = void (__fastcall *)(void *thisptr, void *dummy_edx);
    using CGChatBubbleFrame_GetNewChatBubbleT = uintptr_t *(__thiscall *)(void *thisptr);
    using CGChatBubbleFrame_InitializeT = void (__thiscall *)(uintptr_t *thisptr, uint64_t *unitGuid, char *msg, uint32_t *color);

    CGUnit_C_AddChatBubbleT CGUnit_C_AddChatBubbleOriginal = nullptr;

    // Server-side context for why this patch exists:
    // The packet builder sends senderGuid twice for a subset of message types:
    //   case CHAT_MSG_SAY:
    //   case CHAT_MSG_PARTY:
    //   case CHAT_MSG_YELL:
    //       data << ObjectGuid(senderGuid);
    //       data << ObjectGuid(senderGuid);
    //       break;
    //
    // The second senderGuid is used by the client chat-bubble path. Many other chat
    // message types only send senderGuid once:
    //   default:
    //       data << ObjectGuid(senderGuid);
    //       break;
    //
    // For those single-guid messages, chat bubbles typically do not appear unless we
    // mirror the expected second value at this callsite.
    __declspec(naked) void OnChatMessagePatchFn() {
        // Handle selected chat types:
        // 0x02 = CHAT_CMD_RAID
        // 0x06 = CHAT_CMD_WHISPER
        // 0x57 = CHAT_CMD_RAID_LEADER
        // 0x58 = CHAT_CMD_RAID_WARNING
        // 0x5C = CHAT_CMD_BATTLEGROUND
        // 0x5D = CHAT_CMD_BATTLEGROUND_LEADER
        __asm {
            mov ecx, dword ptr [ebp - 0x8]
            mov edx, dword ptr [ebp - 0xC]
            movzx eax, byte ptr [ebp + 0xF]

            cmp al, 0x2
            je patch_set
            cmp al, 0x6
            je patch_set
            cmp al, 0x57
            je patch_set
            cmp al, 0x58
            je patch_set
            cmp al, 0x5C
            je patch_set
            cmp al, 0x5D
            jne patch_done

        patch_set:
            mov dword ptr [ebp - 0x34], ecx
            mov dword ptr [ebp - 0x38], edx

        patch_done:
            ret
        }
    }

    void ApplyOnChatMessagePatch() {
        auto *patchAddr = reinterpret_cast<std::uint8_t *>(
            static_cast<std::uintptr_t>(Offsets::OnChatMessagePatchCallSite));
        auto const patchTarget = reinterpret_cast<std::uintptr_t>(&OnChatMessagePatchFn);
        auto const rel32 = static_cast<std::int32_t>(
            patchTarget - (reinterpret_cast<std::uintptr_t>(patchAddr) + 5));

        DWORD oldProtect = 0;
        if (!VirtualProtect(patchAddr, 6, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            DEBUG_LOG("Failed to apply OnChatMessage patch: VirtualProtect RW failed");
            return;
        }

        patchAddr[0] = 0xE8;
        std::memcpy(patchAddr + 1, &rel32, sizeof(rel32));
        patchAddr[5] = 0x90;

        DWORD restoreProtect = 0;
        VirtualProtect(patchAddr, 6, oldProtect, &restoreProtect);
        FlushInstructionCache(GetCurrentProcess(), patchAddr, 6);

        DEBUG_LOG("Applied OnChatMessage patch at 0x" << std::hex
            << static_cast<std::uint32_t>(Offsets::OnChatMessagePatchCallSite)
            << std::dec);
    }

    // The CVar that turns bubbles on for a chat kind the client gives none, or nullptr for the kinds the client
    // handles itself (say, yell and party) and the rest
    static const char *CustomBubbleCvar(game::CHAT_COMMAND_ID chatType) {
        switch (chatType) {
            case game::CHAT_CMD_WHISPER:
            case game::CHAT_CMD_WHISPER_INFORM:
                return "NP_ChatBubblesWhisper";
            case game::CHAT_CMD_RAID:
            case game::CHAT_CMD_RAID_LEADER:
            case game::CHAT_CMD_RAID_WARNING:
                return "NP_ChatBubblesRaid";
            case game::CHAT_CMD_BATTLEGROUND:
            case game::CHAT_CMD_BATTLEGROUND_LEADER:
                return "NP_ChatBubblesBattleground";
            default:
                return nullptr;
        }
    }

    // Spawns the bubble as the client's own spawn does, under the custom kind's CVar instead of ChatBubbles
    void __fastcall CGUnit_C_AddChatBubbleHook(uintptr_t *unitPtr,
                                    void *dummy_edx,
                                    game::CHAT_COMMAND_ID chatType,
                                    char *msg) {
        auto const bubbleEnabledCvar = CustomBubbleCvar(chatType);
        if (!bubbleEnabledCvar) {
            CGUnit_C_AddChatBubbleOriginal(unitPtr, dummy_edx, chatType, msg);
            return;
        }

        // a unit with a nameplate shows no bubble, nor does an empty line or a unit with no scene node
        auto const unitBytes = reinterpret_cast<const uint8_t *>(unitPtr);
        if (*reinterpret_cast<const uintptr_t *>(unitBytes + 0xE60) != 0 || !msg || msg[0] == '\0' ||
            *reinterpret_cast<const uintptr_t *>(unitBytes + 0xE0) == 0) {
            return;
        }

        auto const cvarLookup = reinterpret_cast<CVarLookupT>(Offsets::CVarLookup);
        auto *cvar = cvarLookup(bubbleEnabledCvar);
        if (!cvar || cvar->m_intValue == 0) return;

        auto *playerObj = game::GetActivePlayerUnit();
        if (!playerObj) return;

        auto unitPos = game::UnitGetPosition(unitPtr);
        auto playerPos = game::UnitGetPosition(playerObj);

        // the squared NP_ChatBubbleDistance, which the client's spawn reads too
        float distLimitSq = *reinterpret_cast<float *>(Offsets::ChatBubbleDistanceSq);
        float dx = playerPos.x - unitPos.x;
        float dy = playerPos.y - unitPos.y;
        float dz = playerPos.z - unitPos.z;
        if (dx * dx + dy * dy + dz * dz > distLimitSq) return;

        uint32_t color = 0;
        auto const getChatColor = reinterpret_cast<CGChat_GetChatColorT>(Offsets::CGChat_GetChatColor);
        getChatColor(&color, chatType);

        // a new line replaces the unit's bubble
        auto const removeBubble = reinterpret_cast<CGUnit_RemoveChatBubbleT>(Offsets::CGUnit_RemoveChatBubble);
        removeBubble(unitPtr, nullptr);

        auto *currentFrame = *reinterpret_cast<void **>(Offsets::CurrentFramePointer);
        if (!currentFrame) return;

        auto const getNewBubble = reinterpret_cast<CGChatBubbleFrame_GetNewChatBubbleT>(Offsets::CGChatBubbleFrame_GetNewChatBubble);
        uintptr_t *bubbleFrame = getNewBubble(currentFrame);
        if (!bubbleFrame) return;
        unitPtr[0x399] = reinterpret_cast<uintptr_t>(bubbleFrame); // the unit's bubble at +0xE64

        uint64_t unitGuid = game::UnitGetGuid(unitPtr);
        auto const initBubble = reinterpret_cast<CGChatBubbleFrame_InitializeT>(Offsets::CGChatBubbleFrame_Initialize);
        initBubble(bubbleFrame, &unitGuid, msg, &color);
    }

    const HookRegistration kHooks[] = {
        {Offsets::CGUnit_C_AddChatBubble, &CGUnit_C_AddChatBubbleHook, &CGUnit_C_AddChatBubbleOriginal},
    };
}
