#pragma once

#include <array>

namespace gh2::seat_colors
{
    inline constexpr std::array<std::array<float, 3>, 4> kSeats = {{
        {0.8f, 0.18f, 0.14f},
        {0.86f, 0.66f, 0.22f},
        {0.9f, 0.45f, 0.12f},
        {0.89f, 0.84f, 0.7f},
    }};
}
