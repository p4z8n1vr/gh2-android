#pragma once

#include <SDL3/SDL_scancode.h>

#include <array>
#include <cstdint>
#include <mutex>
#include <utility>

namespace gh2::input
{
    // The Android UI thread sends whole chords. Keep each press until a
    // poll sees it, even if a short tap ended between two rendered frames.
    class TouchButtons
    {
        std::mutex mutex;
        unsigned held = 0;
        unsigned pending = 0;

    public:
        void set(int buttons)
        {
            std::lock_guard lock(mutex);
            if (buttons < 0) // ACTION_CANCEL or the Activity lost focus
            {
                held = pending = 0;
                return;
            }
            const auto next = static_cast<unsigned>(buttons);
            pending |= next & ~held;
            held = next;
        }

        bool poll(std::array<bool, SDL_SCANCODE_COUNT> &keys, bool playing)
        {
            std::lock_guard lock(mutex);
            const unsigned buttons = held | std::exchange(pending, 0u);
            if (!buttons)
                return false;

            // TouchControls.kt order. In menus green selects, red goes back.
            const SDL_Scancode codes[] = {
                playing ? SDL_SCANCODE_1 : SDL_SCANCODE_RETURN,
                playing ? SDL_SCANCODE_2 : SDL_SCANCODE_ESCAPE,
                SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
                SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_RSHIFT,
                playing ? SDL_SCANCODE_RETURN : SDL_SCANCODE_TAB,
            };
            for (unsigned i = 0; i < std::size(codes); ++i)
                if (buttons & (1u << i))
                    keys[codes[i]] = true;
            return true;
        }
    };
}
