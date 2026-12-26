#pragma once

#include "host/bindings.h"

#include <cmath>

namespace gh2::input
{
    // GH2's DualShock layout uses L2 L1 R1 R2 X for frets. A RedOctane
    // guitar uses the buttons in kActions. Keep every input source in sync.
    inline constexpr uint16_t kJoypadButtons[kActionCount] = {
        pad::kL2, pad::kL1, pad::kR1, pad::kR2, pad::kCross, pad::kUp, pad::kDown, pad::kStart, pad::kSelect, 0, 0,
    };

    // libpad is active low. D-Left identifies the RedOctane guitar.
    inline uint16_t libpadButtons(const HostPad &port)
    {
        return static_cast<uint16_t>(~(port.pressed | (port.joypad ? 0u : pad::kLeft)));
    }

    inline HostPad padOf(const std::array<float, kActionCount> &held, bool joypad = false)
    {
        HostPad pad;
        pad.joypad = joypad;
        for (int a = 0; a < kActionCount; ++a)
            if (held[a] > kHeld)
                pad.pressed |= joypad ? kJoypadButtons[a] : kActions[a].button;
        pad.ly = static_cast<uint8_t>(std::lround(128.0f * (1.0f - held[kWhammy])));
        return pad;
    }
}
