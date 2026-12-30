#pragma once

#include "render/scene.h"

namespace gh2::cyrillic
{
    // The guest lays out one byte per letter. The renderer supplies the
    // extra glyphs without changing the original disc texture.
    bool extendFont(std::vector<uint8_t> &body, uint32_t version);
    bool draw(const DrawCall &call, std::vector<DrawCall> &draws);
}
