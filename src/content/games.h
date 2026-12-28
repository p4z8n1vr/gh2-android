#pragma once

#include "addresses.h"

#include <cstddef>
#include <optional>
#include <string>

class PS2Runtime;

namespace gh2::games
{
    // Its disc's index in the archive (ark::readFile), once ark::install has
    // run, or none when not mounted.
    std::optional<size_t> disc(const std::string &game);

    bool mounted(const std::string &game);

    void install(PS2Runtime &runtime, const Addresses &addresses);
}
