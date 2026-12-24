#pragma once

#include "disc/disc.h"
#include "runtime/ps2_disc_image.h"

#include <array>

namespace gh2::android
{
    // A disc cut short during copying may still have a matching executable.
    // Check the PS2 archive table and the last byte of each named part before
    // replacing the installed disc. See disc/ark.cpp for the v3 index layout.
    inline bool matchesBuild(const std::filesystem::path &path)
    {
        std::string why;
        auto image = DiscImage::open(path, why);
        DiscImage::Extent header;
        // The runtime reads the whole index into memory when booting.
        if (!image || !image->find("GEN/MAIN.HDR", header) || header.isDir || header.size > 32u * 1024u * 1024u)
            return false;
        std::array<uint32_t, 3> words{};
        if (image->readExtent(header, 0, reinterpret_cast<uint8_t *>(words.data()), sizeof(words)) != sizeof(words)
            || words[0] != 3 || !words[2] || words[2] > (header.size - sizeof(words)) / sizeof(uint32_t))
            return false;

        // Never allocate a table based on a count from an unverified image.
        // ARM64 Android is little endian, like the PS2.
        uint64_t offset = sizeof(words);
        auto nextCount = [&]() -> uint32_t
        {
            uint32_t count;
            if (image->readExtent(header, offset, reinterpret_cast<uint8_t *>(&count), sizeof(count)) != sizeof(count))
                return 0;
            offset += sizeof(count);
            return count;
        };
        for (uint32_t i = 0; i < words[2]; ++i)
        {
            DiscImage::Extent part;
            uint8_t last;
            const uint32_t bytes = nextCount();
            if (!bytes || !image->find("GEN/MAIN_" + std::to_string(i) + ".ARK", part) || part.isDir ||
                bytes > part.size ||
                image->readExtent(part, part.size - 1, &last, 1) != 1)
                return false;
        }
        // Strings, string offsets, and file records. Reject missing or
        // truncated tables even if the ISO still contains every .ARK file.
        for (uint64_t stride : {1u, 4u, 20u})
        {
            const uint32_t count = nextCount();
            if (!count || offset + count * stride > header.size)
                return false;
            offset += count * stride;
        }
        uint8_t last;
        if (image->readExtent(header, offset - 1, &last, 1) != 1)
            return false;
        return !disc::bootElf(path, why).empty();
    }
}
