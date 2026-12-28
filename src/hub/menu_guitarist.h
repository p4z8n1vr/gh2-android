#pragma once

#include "addresses.h"
#include "ps2_runtime.h"

// The quickplay pre-show's guitarist is the outfit's song figure
// (char/<c>/og/<c>.milo), as a song shows it: its guitar loader, hand IK,
// hand drivers and clips (ui/dta/preshow_guitarist.dta). A preview panel of
// its own loads it as ghcsong_<outfit>, which this serves the song figure's
// path for and lets load. It plays the song clips picked for it, again as
// preshow_pick_1.. in every song set (<c>_main.milo), each handing over to
// one of its song idles again as preshow_idle.
namespace gh2::menu_guitarist
{
    // After ark::install, which indexes the discs, and before
    // installGh2xModels, which takes its fixes to the 360's song sets.
    void install(PS2Runtime &runtime, const Addresses &addresses);
}
