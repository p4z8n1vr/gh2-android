#pragma once

#include "addresses.h"

class PS2Runtime;

namespace gh2
{
    void installVideoOptions(PS2Runtime &runtime, const Addresses &addresses);

    // The bits are sample counts. Some mobile GPUs have 1x and 4x but no
    // 2x. Snap a saved setting down, and only cycle through available modes.
    constexpr int selectMsaa(unsigned supported, int requested, int step = 0)
    {
        int modes[5] = {1};
        int at = 0, count = 1;
        for (int mode = 2; mode <= 16; mode *= 2)
        {
            if (!(supported & mode))
                continue;
            if (mode <= requested)
                at = count;
            modes[count++] = mode;
        }
        return modes[(at + step + count) % count];
    }

    void setSupportedMsaa(unsigned supported);
    int msaaSamples();
}
