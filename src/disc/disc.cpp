#include "disc/disc.h"

#include "disc/sha1.h"

#include "runtime/ps2_disc_image.h"

#include <memory>

namespace gh2::disc
{
    namespace
    {
        constexpr uint32_t kMaxSystemCnf = 64u * 1024u;

        std::vector<uint8_t> readFile(DiscImage &image, const std::string &path, uint32_t limit)
        {
            DiscImage::Extent extent;
            if (!image.find(path, extent) || extent.isDir || !extent.size || extent.size > limit)
                return {};
            std::vector<uint8_t> data(extent.size);
            if (image.readExtent(extent, 0, data.data(), data.size()) != data.size())
                return {};
            return data;
        }

        // SYSTEM.CNF's "BOOT2 = cdrom0:\SLUS_214.47;1".
        std::string bootPath(const std::vector<uint8_t> &cnf)
        {
            const std::string text(cnf.begin(), cnf.end());
            const size_t key = text.find("BOOT2");
            if (key == std::string::npos)
                return {};
            const size_t start = text.find("cdrom0:", key);
            const size_t end = text.find_first_of("\r\n", start);
            return start == std::string::npos ? std::string() : text.substr(start, end - start);
        }
    }

    std::string serial(DiscImage &image)
    {
        const std::string boot = bootPath(readFile(image, "SYSTEM.CNF", kMaxSystemCnf));
        const size_t start = boot.find('\\');
        const size_t end = boot.find(';', start);
        if (start == std::string::npos || end == std::string::npos)
            return {};
        return boot.substr(start + 1u, end - start - 1u);
    }

    std::vector<uint8_t> bootElf(const std::filesystem::path &image, std::string &why)
    {
        std::unique_ptr<DiscImage> disc = DiscImage::open(image, why);
        const std::string boot = disc ? bootPath(readFile(*disc, "SYSTEM.CNF", kMaxSystemCnf)) : std::string();
        if (boot.empty())
        {
            if (disc)
                why = "not a PS2 game disc";
            return {};
        }
        // BOOT2 is supplied by the image. A broken path can point to a
        // multi-gigabyte archive instead of the small retail executable.
        std::vector<uint8_t> elf = readFile(*disc, boot, 32u * 1024u * 1024u);
        const std::string sha1 = sha1Hex(elf.data(), elf.size());
        if (sha1 != GHC_RETAIL_SHA1)
        {
            why = boot.find("SLUS_214.47") != std::string::npos
                      ? "Guitar Hero II, but damaged or modified (SHA-1 " + sha1 + ")"
                      : "not Guitar Hero II (it boots " +
                            boot.substr(boot.find('\\') + 1u, boot.find(';') - boot.find('\\') - 1u) + ")";
            return {};
        }
        return elf;
    }
}
