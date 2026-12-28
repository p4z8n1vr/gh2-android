#pragma once

#include "milo/scene.h"

#include <map>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>
namespace gh2::scene
{
    // A sample set as CharBonesSamples keeps one: channels by name
    // (bone_x.quat) in type order, and per sample their values in that
    // order, positions 12 bytes, quats 16 and rotations 4, halved but
    // positions when compressed (LoadData 0x194978).
    struct Samples
    {
        std::vector<std::string> channels;
        uint32_t count = 0u;
        uint32_t compressed = 0u;
        Bytes data;

        size_t width(const std::string &channel) const
        {
            const std::string kind = channel.substr(channel.rfind('.') + 1);
            if (kind == "pos" || kind == "scale")
                return 12u;
            return (kind == "quat" ? 16u : 4u) / (compressed ? 2u : 1u);
        }

        size_t stride() const
        {
            size_t s = 0u;
            for (const std::string &c : channels)
                s += width(c);
            return s;
        }

        // A channel's bytes in a sample, or none.
        std::optional<Bytes> value(const std::string &channel, uint32_t sample) const
        {
            const auto at = place(channel);
            if (!at)
                return std::nullopt;
            const size_t o = m_layout.stride * sample + at->first;
            return Bytes(data.begin() + static_cast<std::ptrdiff_t>(o),
                         data.begin() + static_cast<std::ptrdiff_t>(o + at->second));
        }

    private:
        // Each channel's offset and width in a sample, and the stride,
        // kept for value(): the walk-ons' fitting reads a few channels of
        // every sample many times over (hub/menu_guitarist.cpp reach).
        struct Layout
        {
            size_t channels = 0u;
            uint32_t compressed = 0u;
            std::map<std::string, std::pair<size_t, size_t>> at;
            size_t stride = 0u;
        };
        mutable Layout m_layout;

        std::optional<std::pair<size_t, size_t>> place(const std::string &channel) const
        {
            if (m_layout.compressed != compressed || m_layout.channels != channels.size() || m_layout.at.empty())
            {
                m_layout = {channels.size(), compressed, {}, 0u};
                for (const std::string &c : channels)
                {
                    m_layout.at.emplace(c, std::pair(m_layout.stride, width(c)));
                    m_layout.stride += width(c);
                }
            }
            const auto it = m_layout.at.find(channel);
            return it != m_layout.at.end() ? std::optional(it->second) : std::nullopt;
        }
    };

    // GH2's CharClipSamples (Load, 0x16b608): samples rev, then CharClip
    // (0x197000) rev 5: object header, start, end, rate, flags, play
    // flags, a float, a word, a bool, transitions (a clip, then its beat
    // pairs), events (enter, exit, then timed ones), then three sets.
    struct Gh2Clip
    {
        float start = 0.0f, end = 0.0f, rate = 0.0f;
        size_t events = 0u, eventsEnd = 0u;
        std::vector<Samples> sets;
    };
    constexpr size_t kClipTiming = 17u, kClipFlags = 29u, kClipTransitions = 46u;

    std::optional<Gh2Clip> readGh2Clip(const Bytes &b);
}
