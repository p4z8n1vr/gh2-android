#pragma once

#include "addresses.h"

class PS2Runtime;

namespace gh2
{
    // Localized overrides for the game's tokens. Unmapped tokens keep the
    // original game's names and text.
    void installLocale(PS2Runtime &runtime, const Addresses &addresses);
}
