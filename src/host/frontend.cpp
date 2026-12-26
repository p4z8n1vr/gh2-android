#include "host/frontend.h"

#include "host/audio.h"
#include "host/gles_frontend.h"
#include "host/input.h"
#include "host/song_log.h"
#include "host/vulkan_frontend.h"
#include "runtime/ee_scheduler.h"
#include "settings/settings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <iostream>

namespace gh2
{
    std::chrono::nanoseconds applyFrameRate(PS2Runtime &runtime, SDL_Window *window)
    {
        float displayHz = 0.0f;
        if (const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)))
            displayHz = mode->refresh_rate;
        // No cap is as fast as the game thread goes: the scheduler's
        // shortest period. With vsync, never past what the display shows.
        float hz = static_cast<float>(settings::get(settings::kFrameRateCap));
        if (hz == 0.0f)
            hz = 1000.0f;
        if (settings::get(settings::kVsync) && displayHz > 0.0f)
            hz = std::min(hz, displayHz);
        // frame_step replays at most four PS2 frames in one of ours.
        hz = std::max(hz, 15.0f);
        const auto gamePeriod = std::chrono::nanoseconds(static_cast<int64_t>(1e9 / hz));
        runtime.eeScheduler().setVBlankPeriod(gamePeriod);
        return gamePeriod;
    }

    namespace
    {
        // Keep SDL and the runtime alive while replacing a failed Vulkan window.
        class Frontend final : public PS2Runtime::HostFrontend
        {
            Renderer choice;
            RenderSize size;
            std::unique_ptr<PS2Runtime::HostFrontend> active;

            bool start(PS2Runtime &runtime, const char *title, std::unique_ptr<PS2Runtime::HostFrontend> candidate)
            {
                if (!candidate->initialize(runtime, title))
                {
                    candidate->shutdown(runtime);
                    return false;
                }
                active = std::move(candidate);
                return true;
            }

        public:
            Frontend(Renderer renderer, RenderSize resolution) : choice(renderer), size(resolution) {}

            bool initialize(PS2Runtime &runtime, const char *title) override
            {
                if (!SDL_Init(SDL_INIT_VIDEO))
                {
                    std::cerr << "[sdl] init " << SDL_GetError() << std::endl;
                    return false;
                }
                const bool started = startRenderer(choice, [&](Renderer api) {
                    if (api == Renderer::Vulkan)
                        return start(runtime, title, std::make_unique<VulkanFrontend>(size));
                    if (choice == Renderer::Auto)
                        std::cerr << "[video] Vulkan initialization failed, trying OpenGL ES" << std::endl;
                    return start(runtime, title, std::make_unique<GlesFrontend>(size));
                });
                if (!started)
                {
                    SDL_Quit();
                    return false;
                }
                openInput();
                openAudio();
                return true;
            }

            bool frame(PS2Runtime &runtime) override { return active->frame(runtime); }

            void shutdown(PS2Runtime &runtime) override
            {
                if (!active)
                    return;
                song_log::quit();
                active->shutdown(runtime);
                active.reset();
                closeAudio();
                closeInput();
                SDL_Quit();
            }
        };
    }

    std::unique_ptr<PS2Runtime::HostFrontend> frontend(Renderer renderer, RenderSize size)
    {
        return std::make_unique<Frontend>(renderer, size);
    }
}
