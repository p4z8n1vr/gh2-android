#pragma once

#include "host/renderer.h"
#include "ps2_runtime.h"

#include <chrono>
#include <memory>

struct SDL_Window;

namespace gh2
{
    // Render at display resolution or a fixed height.
    struct RenderSize
    {
        enum Mode
        {
            kWindow,
            kNative,
            kHeight,
        };
        Mode mode = kWindow;
        uint32_t height = 0; // kHeight's
    };

    std::chrono::nanoseconds applyFrameRate(PS2Runtime &runtime, SDL_Window *window);
    std::unique_ptr<PS2Runtime::HostFrontend> frontend(Renderer renderer, RenderSize size);
}
