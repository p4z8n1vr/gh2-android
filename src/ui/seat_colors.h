#pragma once

#include <array>

namespace gh2::seat_colors
{
    struct Game
    {
        const char *game;
        std::array<std::array<float, 3>, 4> seats;
    };
    inline constexpr std::array<Game, 1> kGames = {{
        {"gh2", {{{0.8f, 0.18f, 0.14f}, {0.86f, 0.66f, 0.22f}, {0.9f, 0.45f, 0.12f}, {0.89f, 0.84f, 0.7f}}}},
    }};
}
