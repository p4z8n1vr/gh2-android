#include "disc/disc.h"

#include "content/games.h"
#include "settings/settings.h"
#include "disc/sha1.h"
#include "disc/volume.h"

#include "runtime/ps2_disc_image.h"


#include <algorithm>
#include <cctype>
#include <iostream>
#include <memory>
#include <utility>

namespace gh2::disc
{
    namespace
    {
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

        // The supported game a disc is of (games::of), else "".
        std::string gameOf(const std::filesystem::path &image)
        {
            std::string error;
            const std::unique_ptr<Volume> volume = Volume::open(image, error);
            return volume ? games::of(volume->serial()) : std::string();
        }

        // The games whose discs go beside the game disc, in release order.
        constexpr std::pair<const char *, const char *> kExtras[] = {
            {"gh1", "Guitar Hero"},
            {"gh2x", "Guitar Hero II (Xbox 360)"},
            {"gh80s", "Guitar Hero Encore: Rocks the 80s"},
        };

        const char *extraName(const std::string &game)
        {
            for (const auto &[id, name] : kExtras)
                if (game == id)
                    return name;
            return nullptr;
        }

    }

    std::vector<uint8_t> bootElf(const std::filesystem::path &image, std::string &why)
    {
        std::unique_ptr<DiscImage> disc = DiscImage::open(image, why);
        const std::string boot = disc ? bootPath(readFile(*disc, "SYSTEM.CNF", kMaxSystemCnf)) : std::string();
        const std::string game = gameOf(image);
        if (const char *extra = extraName(game))
        {
            why = std::string(extra) + ", an extra disc, not the game disc";
            return {};
        }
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
            why = game == "gh2" ? "Guitar Hero II, but damaged or modified (SHA-1 " + sha1 + ")"
                                : "not Guitar Hero II (it boots " +
                                      boot.substr(boot.find('\\') + 1u, boot.find(';') - boot.find('\\') - 1u) + ")";
            return {};
        }
        return elf;
    }

    std::vector<std::filesystem::path> images()
    {
        std::vector<std::filesystem::path> images;
        const std::filesystem::path root(settings::userDataPath(""));
        for (const auto &dir : {root, root / "ISO"})
        {
            std::error_code error;
            for (const auto &entry : std::filesystem::directory_iterator(dir, error))
            {
                std::string ext = entry.path().extension().string();
                std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
                if (ext != ".iso" && ext != ".chd" && ext != ".bin")
                    continue;
                if (entry.path().filename() == "save.bin" || entry.path().filename() == "pipelines.bin")
                    continue;
                if (entry.is_regular_file(error))
                    images.push_back(entry.path());
            }
        }
        // settings.ini's [disc] prefer first, then by name.
        const std::string preferred = settings::get(settings::kDiscPrefer) == settings::kIso ? ".iso" : ".chd";
        const auto rank = [&](const std::filesystem::path &image) {
            std::string ext = image.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
            return ext != preferred;
        };
        std::sort(images.begin(), images.end(), [&](const std::filesystem::path &a, const std::filesystem::path &b) {
            return rank(a) != rank(b) ? rank(a) < rank(b) : a < b;
        });
        return images;
    }
}
