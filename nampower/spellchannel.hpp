//
// Created by pmacc on 9/21/2024.
//

#pragma once

#include "main.hpp"

namespace Nampower {
    extern PacketHandlerT SpellChannelStartHandlerOriginal;
    int __stdcall SpellChannelStartHandlerHook(uint32_t *opCode, CDataStore *packet);

    extern PacketHandlerT SpellChannelUpdateHandlerOriginal;
    int __stdcall SpellChannelUpdateHandlerHook(uint32_t *opCode, CDataStore *packet);
}