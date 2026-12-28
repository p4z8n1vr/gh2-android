#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace gh2::disc
{
    // Only an exact match for the recompiled US executable can boot.
    std::vector<uint8_t> bootElf(const std::filesystem::path &image, std::string &why);
}
