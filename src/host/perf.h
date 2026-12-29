#pragma once

// Frame times for the movable performance panel and the end-of-run profiler.

#include "host/scene_renderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace gh2::perf
{
    // The perf_overlay setting's words.
    enum Level
    {
        kOff,
        kFps,   // frames a second and the frame's milliseconds
        kGraph, // and each of the last frames' as a bar, with the worst of them
        kFull,  // and where the frame went: the host's waits and the GPU's passes
    };

    // --profiler: this run writes frametimes.csv as [dev] frame_log
    // does, and prints summary() as it closes.
    void logThisRun();
    bool logging();

    struct Panel
    {
        int32_t x = 0, y = 0; // window pixels from the top left
        uint32_t width = 0, height = 0;

        // Both backends copy opaque pixels. Leave the game visible in the
        // corners by copying only the spans inside a rounded rectangle.
        void strips(auto emit) const
        {
            const int radius = std::min(int(height / 2), int(width / 26));
            int top = 0, inset = radius;
            for (int row = 0; row < radius; ++row)
            {
                const float dy = radius - row - 0.5f;
                const int next = radius - int(std::lround(std::sqrt(radius * radius - dy * dy)));
                if (next == inset)
                    continue;
                if (row > top)
                {
                    emit(inset, top, int(width) - 2 * inset, row - top);
                    emit(inset, int(height) - row, int(width) - 2 * inset, row - top);
                }
                top = row;
                inset = next;
                if (!inset)
                    break;
            }
            emit(0, top, int(width), int(height) - 2 * top);
        }
    };

    class Times
    {
    public:
        // A frame presented, whether it shows a new game frame, by what it
        // waited for the game's frame, what recording its draws took, and the
        // GPU's passes.
        void add(bool isNew, float waitMs, float recordMs, const SceneStats &scene);

        // RGBA8 panel and its bounds in the output window. Empty for kOff.
        const std::vector<uint8_t> &draw(int level, uint32_t windowWidth, uint32_t windowHeight, Panel &panel);

        // Every frame since the first, for the log.
        std::string summary() const;

    private:
        void reportSize(float width, float height);
        float m_widthFraction = 0.0f, m_heightFraction = 0.0f;

        static constexpr size_t kRecent = 156; // the panel's width inside its edges

        std::chrono::steady_clock::time_point m_last{};
        float m_recent[kRecent]{}; // frame milliseconds, a ring
        size_t m_at = 0;
        uint64_t m_frames = 0;
        // What the panel reads, taken a few times a second so it can be read.
        float m_shownMs = 0.0f, m_shownWorst = 0.0f, m_shownWait = 0.0f, m_shownRecord = 0.0f;
        float m_shownGpu[std::size(kGpuSpans)]{};
        float m_wait = 0.0f, m_record = 0.0f;
        float m_gpu[std::size(kGpuSpans)]{};

        std::vector<float> m_all, m_allWait, m_allRecord, m_allGpu[std::size(kGpuSpans)];
        // How long each game frame stayed on screen: a stalled game thread
        // repeats the picture at full rate, which the frame times above
        // cannot see.
        std::chrono::steady_clock::time_point m_lastNew{};
        std::vector<float> m_allHeld;
        std::vector<uint8_t> m_small, m_pixels;
    };
}
