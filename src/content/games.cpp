#include "content/games.h"

#include "disc/ark.h"
#include "script.h"

namespace gh2::games
{
    namespace
    {
        script::Node mountedCommand(const script::Call &call)
        {
            return {mounted(call.symbol(1)) ? 1u : 0u, script::kInt};
        }
    }

    std::optional<size_t> disc(const std::string &game)
    {
        return game == "gh2" ? ark::discWithSerial("SLUS_214.47") : std::nullopt;
    }

    bool mounted(const std::string &game) { return disc(game).has_value(); }

    void install(PS2Runtime &, const Addresses &)
    {
        script::addCommand("mounted", mountedCommand);
    }
}
