#pragma once

#include "host/action_pad.h"

#include <algorithm>
#include <array>
#include <mutex>
#include <utility>

namespace gh2::input
{
    // Menus are polled by SDL. During a song only the guest's scePadRead
    // consumes touch input, so rendering a frame cannot eat a short tap.
    class TouchButtons
    {
        static constexpr unsigned kFrets = 0x1f;
        static constexpr unsigned kStrums = (1u << 5) | (1u << 6);
        static constexpr unsigned kExtras = (1u << 7) | (1u << 8);
        std::mutex mutex;
        bool playing = false;
        unsigned held = 0, blocked = 0, pending = 0;
        float bend = 0, peak = 0;

        // Save the exact fret mask at each strum edge. Bound the backlog
        // after a stall so old notes cannot play long after the UI recovers.
        std::array<unsigned, 4> strikes{};
        size_t first = 0, count = 0;
        unsigned lastStrum = 0;

        void clearPending()
        {
            pending = lastStrum = 0;
            first = count = 0;
            peak = 0;
        }

    public:
        void setPlaying(bool on)
        {
            std::lock_guard lock(mutex);
            if (playing == on)
                return;
            playing = on;
            clearPending();
            // Allow pre-held frets at song start, but don't strum with a
            // menu arrow or select Resume with a fret held across pause.
            blocked = on ? held & ~kFrets : held;
        }

        void set(int buttons, float whammy = 0)
        {
            std::lock_guard lock(mutex);
            if (buttons < 0)
            {
                held = blocked = 0;
                bend = 0;
                clearPending();
                return;
            }
            const unsigned next = static_cast<unsigned>(buttons);
            const unsigned down = next & ~held;
            held = next;
            blocked &= held;
            bend = std::clamp(whammy, 0.0f, 1.0f);
            if (!playing)
            {
                pending |= down;
                return;
            }

            peak = std::max(peak, bend);
            pending |= down & kExtras;
            if (down & kFrets)
                pending = (pending & ~kFrets) | (held & kFrets);
            if (down & kStrums)
            {
                if (count == strikes.size())
                {
                    first = (first + 1) % strikes.size();
                    --count;
                }
                strikes[(first + count++) % strikes.size()] = held & ~blocked & (kFrets | kStrums);
                pending &= ~kFrets;
            }
        }

        bool pollMenu(std::array<bool, SDL_SCANCODE_COUNT> &keys)
        {
            std::lock_guard lock(mutex);
            if (playing)
                return false;
            const unsigned buttons = (held & ~blocked) | std::exchange(pending, 0u);
            constexpr SDL_Scancode codes[] = {
                SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5,
                SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_TAB,
            };
            for (unsigned i = 0; i < std::size(codes); ++i)
                if (buttons & (1u << i))
                    keys[codes[i]] = true;
            return buttons != 0;
        }

        void applyTo(HostPad &port)
        {
            std::lock_guard lock(mutex);
            if (!playing)
                return;
            unsigned buttons = held & ~blocked;
            buttons |= pending & kExtras;
            pending &= ~kExtras;
            if (count)
            {
                const unsigned strike = strikes[first];
                buttons = (buttons & kExtras) | (strike & kFrets);
                // A second tap on the same arrow needs a released sample
                // even if both taps happened between guest reads.
                if (!(lastStrum & strike))
                {
                    buttons |= strike & kStrums;
                    first = (first + 1) % strikes.size();
                    --count;
                }
            }
            else
            {
                if (!(buttons & kFrets))
                    buttons |= pending & kFrets;
                pending &= ~kFrets;
            }
            lastStrum = buttons & kStrums;

            // TouchLayout order has Star Power before Start.
            constexpr Action actions[] = {
                kGreen, kRed, kYellow, kBlue, kOrange, kStrumUp, kStrumDown, kStarPower, kStart,
            };
            std::array<float, kActionCount> values{};
            for (unsigned i = 0; i < std::size(actions); ++i)
                if (buttons & (1u << i))
                    values[actions[i]] = 1.0f;
            values[kWhammy] = std::max(bend, std::exchange(peak, 0.0f));
            const HostPad touch = padOf(values, port.joypad);
            port.pressed |= touch.pressed;
            port.ly = std::min(port.ly, touch.ly);
        }
    };

    // Only scePadRead consumes a strike. Script and movie queries use hostPad.
    HostPad readGamePad(int seat);
}
