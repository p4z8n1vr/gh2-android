#pragma once


#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace gh2::disc
{
    constexpr const char *kFolder = "PUT_DISC_HERE";

    // Only an exact match for the recompiled US executable can boot.
    std::vector<uint8_t> bootElf(const std::filesystem::path &image, std::string &why);

    // The images in folder(): settings.ini's [disc] prefer first, then by
    // name.
    std::vector<std::filesystem::path> images();
}
