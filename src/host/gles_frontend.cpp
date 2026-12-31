#include "host/gles_frontend.h"

#include "host/boot_picture.h"
#include "host/gles_renderer.h"
#include "host/input.h"
#include "host/perf.h"
#include "host/song_log.h"
#include "movie/screen.h"
#include "settings/settings.h"

#include <SDL3/SDL.h>
#include <GLES3/gl31.h>

#include <algorithm>
#include <cmath>
#include <iostream>

namespace gh2
{
    struct GlesFrontend::State
    {
        SDL_Window *window = nullptr;
        int windowWidth = 0, windowHeight = 0;
        SDL_GLContext context = nullptr;
        GlesRenderer renderer;
        Frame shown;
        movie::Picture movie;
        std::optional<boot_picture::Picture> boot;
        bool first = true, mouseKept = false;
        std::chrono::nanoseconds period{};
        perf::Times times;

        bool configure()
        {
            if (!context)
            {
                std::cerr << "[gles] context " << SDL_GetError() << std::endl;
                return false;
            }
            if (!SDL_GL_SetSwapInterval(settings::get(settings::kVsync) ? 1 : 0))
                std::cerr << "[gles] swap interval " << SDL_GetError() << std::endl;
            return renderer.initialize(settings::get(settings::kMsaa), Filters::current(),
                                       settings::get(settings::kAnisotropy));
        }

        SDL_Rect viewport(float aspect)
        {
            SDL_GetWindowSizeInPixels(window, &windowWidth, &windowHeight);
            const int w = windowWidth, h = windowHeight;
            int width = std::min(w, int(std::lround(h * aspect)));
            int height = std::min(h, int(std::lround(w / aspect)));
            return {(w - width) / 2, (h - height) / 2, width, height};
        }

        void clearWindow()
        {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
        }

        bool swap()
        {
            const GLenum error = glGetError();
            if (error != GL_NO_ERROR)
            {
                std::cerr << "[gles] present error " << error << std::endl;
                return false;
            }
            if (SDL_GL_SwapWindow(window))
                return true;
            std::cerr << "[gles] swap " << SDL_GetError() << std::endl;
            return false;
        }

        void overlay(int level)
        {
            perf::Panel panel;
            const auto &pixels = times.draw(level, windowWidth, windowHeight, panel);
            if (!pixels.empty())
                renderer.picture(pixels.data(), panel.width, panel.height, panel.x,
                                 windowHeight - panel.y - int(panel.height), panel.width, panel.height, true);
        }
    };

    GlesFrontend::GlesFrontend(RenderSize size) : m_renderSize(size) {}
    GlesFrontend::~GlesFrontend() = default;

    bool GlesFrontend::initialize(PS2Runtime &runtime, const char *title)
    {
        m_state = std::make_unique<State>();
        State &s = *m_state;
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        const int width = settings::get(settings::kWidescreen) ? 1280 : 960;
        s.window = SDL_CreateWindow(title, width, 720,
                                    SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!s.window)
        {
            std::cerr << "[gles] window " << SDL_GetError() << std::endl;
            return false;
        }
        SDL_SetWindowFullscreen(s.window, true);
        SDL_SyncWindow(s.window);
        s.context = SDL_GL_CreateContext(s.window);
        if (!s.configure())
            return false;
        s.period = applyFrameRate(runtime, s.window);
        s.boot = boot_picture::kept();
        if (s.boot)
        {
            const auto rect = s.viewport(s.boot->aspect);
            s.clearWindow();
            s.renderer.picture(s.boot->rgba.data(), s.boot->width, s.boot->height, rect.x, rect.y, rect.w, rect.h);
            return s.swap();
        }
        return true;
    }

    bool GlesFrontend::frame(PS2Runtime &runtime)
    {
        State &s = *m_state;
        SDL_Event event;
        bool changed = false;
        while (SDL_PollEvent(&event))
        {
            switch (event.type)
            {
            case SDL_EVENT_QUIT:
                return false;
            case SDL_EVENT_JOYSTICK_ADDED:
            case SDL_EVENT_JOYSTICK_REMOVED:
                changed = true;
                break;
            case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
            case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED:
                s.period = applyFrameRate(runtime, s.window);
                break;
            case SDL_EVENT_RENDER_DEVICE_RESET:
                // SDL Android has already made its replacement EGL context current.
                s.context = SDL_GL_GetCurrentContext();
                s.renderer.contextLost();
                if (!s.configure())
                    return false;
                break;
            }
        }
        if ((SDL_GetWindowFlags(s.window) & SDL_WINDOW_MINIMIZED) || !SDL_GL_GetCurrentContext())
        {
            SDL_Delay(16);
            return true;
        }
        if (flying() != s.mouseKept)
        {
            s.mouseKept = flying();
            SDL_SetWindowRelativeMouseMode(s.window, s.mouseKept);
        }
        pollInput(changed);
        using Clock = std::chrono::steady_clock;
        using Ms = std::chrono::duration<float, std::milli>;
        const auto start = Clock::now();
        const bool playing = movie::latestPicture(s.movie);
        const auto timeout = std::chrono::duration_cast<std::chrono::microseconds>(s.period * 2);
        const bool fresh = !playing && frames().latest(s.shown, timeout);
        const auto ready = Clock::now();
        const Frame &frame = s.shown;
        const bool keep = s.first && fresh && !frame.draws.empty();
        if (keep)
        {
            s.first = false;
            s.boot.reset();
        }
        const auto rect = s.viewport(playing ? 4.f / 3.f : s.boot ? s.boot->aspect : frame.displayAspect);
        if (rect.w <= 0 || rect.h <= 0)
            return true;
        s.clearWindow();
        if (playing)
            s.renderer.picture(s.movie.rgba.data(), s.movie.width, s.movie.height, rect.x, rect.y, rect.w, rect.h);
        else if (s.boot)
            s.renderer.picture(s.boot->rgba.data(), s.boot->width, s.boot->height, rect.x, rect.y, rect.w, rect.h);
        else
        {
            int width = frame.width, height = frame.height;
            if (m_renderSize.mode == RenderSize::kHeight)
            {
                height = m_renderSize.height;
                width = std::lround(height * frame.displayAspect / 2.f) * 2;
            }
            else if (m_renderSize.mode == RenderSize::kWindow)
            {
                const int scale = settings::get(settings::kRenderScale);
                width = std::max(1, rect.w * scale / 100);
                height = std::max(1, rect.h * scale / 100);
            }
            if (!s.renderer.draw(frame, width, height))
                return false;
            if (keep)
            {
                boot_picture::Picture picture;
                picture.width = width;
                picture.height = height;
                picture.aspect = frame.displayAspect;
                s.renderer.readPixels(picture.rgba);
                boot_picture::keep(std::move(picture));
            }
            s.renderer.present(rect.x, rect.y, rect.w, rect.h);
        }
        const int level = playing || s.first ? perf::kOff : settings::get(settings::kPerfOverlay);
        s.overlay(level);
        const auto submitted = Clock::now();
        if (!s.swap())
            return false;
        const float wait = Ms(ready - start).count(), record = Ms(submitted - ready).count();
        s.times.add(fresh || playing, wait, record, {});
        song_log::present(fresh, 0.f, record, wait, Ms(Clock::now() - submitted).count());
        return true;
    }

    void GlesFrontend::shutdown(PS2Runtime &)
    {
        if (!m_state)
            return;
        auto *window = m_state->window;
        auto context = m_state->context;
        if (context && SDL_GL_GetCurrentContext() != context)
            m_state->renderer.contextLost();
        m_state.reset();
        if (context)
            SDL_GL_DestroyContext(context);
        if (window)
            SDL_DestroyWindow(window);
    }
}
