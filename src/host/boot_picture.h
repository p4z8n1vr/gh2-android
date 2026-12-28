#pragma once

// Cache the first frame while the recompiled game starts.
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace gh2::boot_picture
{
    struct Picture
    {
        uint32_t width = 0, height = 0;
        float aspect = 4.0f / 3.0f; // shown at
        std::vector<uint8_t> rgba;
    };

    // Set the cache key before either renderer opens its window.
    void selectDisc(const std::filesystem::path &image);
    std::optional<Picture> kept();

    // Kept for the next boot, written on a thread of its own.
    void keep(Picture picture);
}
