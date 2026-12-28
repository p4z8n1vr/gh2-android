#include "ui/menus.h"

#include "build_info.h"
#include "content/locale.h"
#include "dta.h"
#include "script.h"

#include <SDL3/SDL.h>

#include <string>

namespace gh2
{
    namespace
    {
        // {quit_app}: closes the app as closing its window does.
        script::Node quitApp(const script::Call &)
        {
            SDL_Event event{};
            event.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&event);
            return {};
        }
    }

    void installMenus(PS2Runtime &)
    {
        script::addCommand("quit_app", quitApp);
        // The main menu's version line (main_menu.dta).
        script::patchUi("{set $ghc_version \"" + build::shownVersion() + "\"}");
        // The menus' rules (config/menus.toml), then what applies them.
        script::patchUi(kMenuRulesDta);
        script::patchUi(kSfxDta);
        script::patchUi(kFretsDta);
        script::patchUi(kPickerDta);
        // Before the screens that hold its panel (ui/players.h).
        script::patchUi(kProfilesDta);
        script::patchUi(kMainMenuDta);
        script::patchUi(kHighscorePanelDta);
        script::patchUi(kSelCharacterDta);
        script::patchUi(kQuickplayDta);
        script::patchUi(kCampaignsDta);
        // Before the pickers, whose character screen keeps its panel loaded.
        script::patchUi(kPreshowGuitaristDta);
        script::patchUi(kQuickplayPickersDta);
        script::patchUi(kQuickplaySetupDta);
        // After the pickers, whose venue screen Face-Off's maps take.
        script::patchUi(kMultiplayerDta);
        script::patchUi(kInSongDta);
        locale::add("campaign_gh2", "GUITAR HERO II");
        locale::add("campaign_gh2x", "GUITAR HERO 2X");
        locale::add("ghc_setlist", "SETLIST");
        locale::add("ghc_sort", "SORT");
        locale::add("ghc_section", "SECTION");
        locale::add("ghc_map", "MAP");
        locale::add("ghc_hd", "HD");
        locale::add("ghc_sd", "SD");
        // Face-Off's, each player's look in turn (ui/dta/multiplayer.dta).
        locale::add("ghc_hd_hd", "HD / HD");
        locale::add("ghc_hd_sd", "HD / SD");
        locale::add("ghc_sd_hd", "SD / HD");
        locale::add("ghc_sd_sd", "SD / SD");
        locale::add("setlist_gh2", "GH2");
        locale::add("setlist_gh2x", "GH2X");
    }
}
