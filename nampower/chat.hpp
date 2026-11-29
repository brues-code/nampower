#pragma once

#include "main.hpp"

namespace Nampower {
    extern CGUnit_C_AddChatBubbleT CGUnit_C_AddChatBubbleOriginal;
    void __fastcall CGUnit_C_AddChatBubbleHook(uintptr_t *unitPtr,
                                    void *dummy_edx,
                                    game::CHAT_COMMAND_ID chatType,
                                    char *msg);

    void ApplyOnChatMessagePatch();
}

