#pragma once

#include <string>
#include <string_view>

namespace gh2::language
{
    // Set once by the launcher before the game process starts its worker threads.
    inline bool indonesian = false;

    inline const char *text(const char *english, const char *id)
    {
        return indonesian ? id : english;
    }

    // The port's UI scripts also contain literal captions, outside Locale::Localize.
    std::string_view label(std::string_view original);
    void translateUi(std::string &script);
}
