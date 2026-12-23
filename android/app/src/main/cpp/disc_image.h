#pragma once

#include "disc/disc.h"
#include "runtime/ps2_disc_image.h"

#include <array>

namespace gh2::android
{
    // A disc cut short during copying may still have a matching executable.
    // Check the PS2 archive table and the last byte of each named part before
    // replacing the installed disc. The header uses little-endian words.
    inline bool matchesBuild(const std::filesystem::path &path)
    {
        std::string why;
        auto image = DiscImage::open(path, why);
        DiscImage::Extent header;
        if (!image || !image->find("GEN/MAIN.HDR", header) || header.isDir)
            return false;
        std::array<uint32_t, 3> words{};
        if (image->readExtent(header, 0, reinterpret_cast<uint8_t *>(words.data()), sizeof(words)) != sizeof(words)
            || words[0] != 3 || !words[2] || words[2] > (header.size - sizeof(words)) / sizeof(uint32_t))
            return false;

        for (uint32_t i = 0; i < words[2]; ++i)
        {
            DiscImage::Extent part;
            uint8_t last;
            if (!image->find("GEN/MAIN_" + std::to_string(i) + ".ARK", part) || part.isDir || !part.size ||
                image->readExtent(part, part.size - 1, &last, 1) != 1)
                return false;
        }
        return !disc::bootElf(path, why).empty();
    }
}
