#pragma once

#include "settings/settings.h"

#include <algorithm>
#include <cstdint>

namespace gh2
{
    // Shared order and parameters for filter.frag on both backends.
    struct Filters
    {
        enum Pass { Fxaa, Temporal, Easu, Rcas };
        bool fxaa = false, temporal = false, fsr = false;

        int quality = 1, preset = 1;
        bool fsr2 = false;

        static Filters current(bool supportsFsr2 = false)
        {
            const int mode = settings::get(settings::kFsr);
            const bool fsr2 = mode == 2 && supportsFsr2;
            const bool taa = !fsr2 && settings::get(settings::kTemporalAa);
            const bool fxaa = !fsr2 && !taa && settings::get(settings::kFxaa);
            int preset = settings::get(settings::kFsrQuality);
            // Match named presets when Auto falls back to the spatial upscaler.
            if (mode == 2 && !fsr2)
                preset = std::min(preset + 1, 3);
            return {fxaa, taa, mode != 0, settings::get(settings::kAaQuality), preset, fsr2};
        }

        bool enabled() const { return fxaa || temporal || fsr; }

        // The `index`th of the Halton sequence in `base`, from 1: points
        // that fill 0 to 1 evenly however many are taken.
        static float halton(uint32_t index, uint32_t base)
        {
            float at = 0.0f, part = 1.0f;
            for (; index != 0u; index /= base)
            {
                part /= static_cast<float>(base);
                at += part * static_cast<float>(index % base);
            }
            return at;
        }

        uint32_t phases() const
        {
            if (fsr2)
            {
                const float scale = scaleTenths() * 0.1f;
                return uint32_t(8 * scale * scale);
            }
            return 4u << quality;
        }

        // FSR 1 starts at Ultra Quality. FSR 2 ends at Ultra Performance.
        uint32_t scaleTenths() const
        {
            constexpr uint32_t ratios[] = {13, 15, 17, 20, 30};
            return ratios[preset + (fsr2 ? 1 : 0)];
        }

        uint32_t inputSize(uint32_t output) const
        {
            const uint32_t ratio = scaleTenths();
            return fsr ? std::max(1u, (10 * output + ratio / 2) / ratio) : output;
        }
    };
}
