#pragma once

// Quickplay posters use the venue drawings and ribbons on GH2's map.
// The host crops, labels and frames them using art from the player's disc.

#include "render/scene.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace gh2::venue_posters
{
    // A poster's size, tape margin and all: its alpha clear round the paper.
    constexpr int kWidth = 460, kHeight = 691;

    struct Venue
    {
        const char *venue; // {campaigns venues}
        const char *art;   // its art's name
        const char *title;
    };

    // Named GH2 venues. The song defaults poster uses "unknown".
    const std::vector<Venue> &venues();
    std::shared_ptr<const TextureData> poster(const std::string &venue);

    // Warm the cache on a worker thread after ark::install.
    void prepare();
}
