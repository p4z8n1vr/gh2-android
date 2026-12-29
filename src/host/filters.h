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

        static Filters current()
        {
            const bool taa = settings::get(settings::kTemporalAa) != 0;
            return {!taa && settings::get(settings::kFxaa) != 0, taa, settings::get(settings::kFsr) != 0};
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

        // FSR 1 Quality renders at two thirds of each output dimension.
        uint32_t inputSize(uint32_t output) const
        {
            return fsr ? std::max(1u, (2 * output + 1) / 3) : output;
        }
    };
}
