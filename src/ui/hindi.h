#pragma once

#include "render/scene.h"

#include <string>
#include <string_view>

namespace gh2::devanagari
{
    // Keep ASCII and Latin-1 intact, including the game's ellipsis at 0x85.
    // The first 16 symbols are hexadecimal digits, the last six add width.
    inline constexpr unsigned char kCodes[] = {
        0x80, 0x81, 0x82, 0x83, 0x84, 0x86, 0x87, 0x88,
        0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 0x90,
        0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f,
    };
    constexpr float advance(size_t symbol) { return (symbol < 16 ? 1 : symbol - 15) * 0.2f; }

    std::string encode(std::string_view utf8);
    size_t wordBoundary(std::string_view line, size_t end);
    void mapWords(MeshData &mesh, Material &material);
}
