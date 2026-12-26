#pragma once


#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace gh2::disc
{
    // Only an exact match for the recompiled US executable can boot.
    std::vector<uint8_t> bootElf(const std::filesystem::path &image, std::string &why);

    // The images in GH2 and GH2/ISO: settings.ini's [disc] prefer first, then by
    // name.
    std::vector<std::filesystem::path> images();
}
