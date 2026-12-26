#include "host/audio.h"

#include "dev/timing.h"
#include "host/song_log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <vector>

namespace gh2
{
    namespace
    {
        std::atomic<AudioSource> s_source{nullptr};
        std::atomic<AudioSource> s_movieSource{nullptr};
        SDL_AudioStream *s_stream = nullptr;
        float s_periodMs = 0.0f; // the device's buffer

        void render(std::vector<float> &buffer, size_t frames)
        {
            buffer.assign(frames * 2u, 0.0f);
            if (AudioSource source = s_source.load(std::memory_order_acquire))
                source(buffer.data(), frames);
            if (AudioSource movie = s_movieSource.load(std::memory_order_acquire))
                movie(buffer.data(), frames);
        }

        // SDL asks for bytes as the device drains, and gets exactly that many.
        void pull(void *, SDL_AudioStream *stream, int additional, int)
        {
            static std::vector<float> buffer;
            const size_t frames = static_cast<size_t>(additional) / (2u * sizeof(float));
            if (frames == 0u)
                return;
            static std::chrono::steady_clock::time_point lastPull;
            const auto pulled = std::chrono::steady_clock::now();
            if (lastPull != std::chrono::steady_clock::time_point{})
                song_log::audioPull(std::chrono::duration<float, std::milli>(pulled - lastPull).count(), s_periodMs);
            lastPull = pulled;
            if (timing::on())
            {
                static uint64_t last = 0;
                const uint64_t now = timing::now();
                if (last != 0u)
                    timing::span(timing::kPullInterval, last, now);
                last = now;
                timing::sample(timing::kPullFrames, static_cast<double>(frames));
                timing::sample(timing::kPullQueued, SDL_GetAudioStreamQueued(stream) / (2.0 * sizeof(float)) * 1000.0 / kAudioRate);
            }
            render(buffer, frames);
            SDL_PutAudioStreamData(stream, buffer.data(), static_cast<int>(frames * 2u * sizeof(float)));
        }

    }

    void openAudio()
    {
        // About 10 ms a device period: the note chart is timed against it.
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        {
            std::cerr << "[audio] init: " << SDL_GetError() << std::endl;
            return;
        }
        const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, static_cast<int>(kAudioRate)};
        s_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, pull, nullptr);
        if (!s_stream)
        {
            std::cerr << "[audio] open: " << SDL_GetError() << std::endl;
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            return;
        }
        SDL_ResumeAudioStreamDevice(s_stream);
        SDL_AudioSpec got{};
        int frames = 0;
        const SDL_AudioDeviceID device = SDL_GetAudioStreamDevice(s_stream);
        SDL_GetAudioDeviceFormat(device, &got, &frames);
        const char *name = SDL_GetAudioDeviceName(device);
        s_periodMs = static_cast<float>(frames) * 1000.0f / static_cast<float>(std::max(got.freq, 1));
        std::cerr << "[audio] " << SDL_GetCurrentAudioDriver() << ", \"" << (name ? name : "?") << "\", " << got.freq
                  << " Hz, " << got.channels << " ch, buffer " << frames << " frames (" << s_periodMs << " ms)"
                  << std::endl;
    }

    void closeAudio()
    {
        if (s_stream)
        {
            SDL_DestroyAudioStream(s_stream);
            s_stream = nullptr;
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
    }

    void setAudioSource(AudioSource source)
    {
        s_source.store(source, std::memory_order_release);
    }

    void setMovieAudioSource(AudioSource source)
    {
        s_movieSource.store(source, std::memory_order_release);
    }
}
