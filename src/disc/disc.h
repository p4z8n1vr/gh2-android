#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

class DiscImage;

namespace gh2::disc
{
    // The boot executable name from SYSTEM.CNF, without the ISO version.
    std::string serial(DiscImage &image);

    // Only an exact match for the recompiled US executable can boot.
    std::vector<uint8_t> bootElf(const std::filesystem::path &image, std::string &why);
}
