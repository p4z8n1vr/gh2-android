#pragma once

// GH2 stores extra finishes in its guitar scenes. Offer those finishes,
// the controller and the air guitar through the normal store and picker.
// Display names and descriptions come from guitar_copy.dta.

#include "formats/dtb.h"

namespace gh2
{
    // Extend the guitar and store configs together.
    bool offerHiddenGuitars(dtb::Node &guitars, dtb::Node &store);

    // Register the additional locale tokens.
    void installGuitarCopy();

    // After ark::install, and before locale::install.
    void installHiddenGuitars();
}
