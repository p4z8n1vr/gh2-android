#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

namespace gh2
{
    // The rate the SPU2 mixes at, and so the rate a source renders at.
    constexpr uint32_t kAudioRate = 48000u;

    // Adds `frames` frames of interleaved stereo float into `out`. Called on
    // the audio thread. The source's clock is the device's: the synth ticks
    // as it is pulled.
    using AudioSource = void (*)(float *out, size_t frames);

    void openAudio();
    void closeAudio();

    // What is pulled. Silence until one is set; settable any time.
    void setAudioSource(AudioSource source);

    // A movie's soundtrack, mixed over the first source. Null for none.
    void setMovieAudioSource(AudioSource source);
}
