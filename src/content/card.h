#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace gh2::content
{
    // The disc's save icon (.icn), as config/mc.dta's ps2_icon names it
    // under mc/. Any thread.
    std::optional<std::vector<uint8_t>> cardIcon(size_t disc);
}
