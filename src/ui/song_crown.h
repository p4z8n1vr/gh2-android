#pragma once

#include "addresses.h"

class PS2Runtime;

namespace gh2
{
    // Mark full combos for the current difficulty on the GH2 career and
    // Quickplay song lists. Call after ark::install.
    void installSongCrown(PS2Runtime &runtime, const Addresses &addresses);
}
