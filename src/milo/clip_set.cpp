#include "milo/clip_set.h"

#include <cstring>

namespace gh2::scene
{
    using milo::str;
    using milo::u32;

    namespace
    {
        // Sample sets' headers, then their data. LoadHeader (0x194630) at
        // GH2's (10) a count, names, ten type offsets, compression and
        // samples.
        std::optional<std::vector<Samples>> readSamples(const Bytes &b, size_t o, uint32_t rev, int sets)
        {
            std::vector<Samples> out(static_cast<size_t>(sets));
            for (Samples &s : out)
            {
                const uint32_t n = u32(b, o);
                o += 4u;
                for (uint32_t i = 0; i < n && o < b.size(); ++i)
                    s.channels.push_back(str(b, o));
                if (rev >= 10u)
                {
                    o += 40u;
                    s.compressed = u32(b, o);
                    s.count = u32(b, o + 4u);
                }
                else
                {
                    s.count = u32(b, o);
                    s.compressed = u32(b, o + 4u);
                }
                o += 8u;
            }
            for (Samples &s : out)
            {
                const size_t size = s.stride() * s.count;
                if (o + size > b.size())
                    return std::nullopt;
                s.data.assign(b.begin() + static_cast<std::ptrdiff_t>(o),
                              b.begin() + static_cast<std::ptrdiff_t>(o + size));
                o += size;
            }
            return out;
        }
    }

    std::optional<Gh2Clip> readGh2Clip(const Bytes &b)
    {
        const uint32_t rev = u32(b, 0u);
        if (u32(b, 4u) != 5u)
            return std::nullopt;
        Gh2Clip clip;
        std::memcpy(&clip.start, b.data() + kClipTiming, 4u);
        std::memcpy(&clip.end, b.data() + kClipTiming + 4u, 4u);
        std::memcpy(&clip.rate, b.data() + kClipTiming + 8u, 4u);
        size_t p = kClipTransitions;
        const uint32_t clips = u32(b, p);
        p += 4u;
        for (uint32_t i = 0; i < clips; ++i)
        {
            str(b, p);
            p += 4u + 8u * u32(b, p);
        }
        clip.events = p;
        str(b, p);
        str(b, p);
        const uint32_t timed = u32(b, p);
        p += 4u;
        for (uint32_t i = 0; i < timed; ++i)
        {
            p += 4u;
            str(b, p);
        }
        clip.eventsEnd = p;
        auto sets = readSamples(b, p, rev, rev < 8u ? 2 : 3);
        if (!sets)
            return std::nullopt;
        clip.sets = std::move(*sets);
        return clip;
    }
}
