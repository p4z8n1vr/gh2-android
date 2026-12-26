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
        bool playing = false, gamepad = false;
        unsigned held = 0, blocked = 0, pending = 0;
        float bend = 0, peak = 0;

        // Store complete chords and their rising edges between guest reads.
        // A bounded queue keeps a stall from replaying a long backlog.
        struct Strike
        {
            unsigned buttons, edges;
        };
        std::array<Strike, 4> strikes{};
        size_t first = 0, count = 0;
        unsigned lastButtons = 0;

        void enqueue(unsigned buttons, unsigned edges)
        {
            if (count == strikes.size())
            {
                first = (first + 1) % strikes.size();
                --count;
            }
            strikes[(first + count) % strikes.size()] = {buttons, edges};
            ++count;
        }

        void clearPending()
        {
            pending = lastButtons = 0;
            first = count = 0;
            peak = 0;
        }

    public:
        void setPlaying(bool on, bool asGamepad)
        {
            std::lock_guard lock(mutex);
            if (playing == on)
                return;
            playing = on;
            gamepad = asGamepad;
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
            if (gamepad)
            {
                // Android delivers each finger separately. Merge additions
                // to an unread chord, but preserve releases and fresh taps.
                const unsigned frets = held & kFrets;
                if (down & kFrets)
                {
                    if (count)
                    {
                        Strike &prev = strikes[(first + count - 1) % strikes.size()];
                        if ((prev.buttons & frets) == prev.buttons && !(prev.buttons & down))
                        {
                            prev.buttons = frets;
                            prev.edges |= down & kFrets;
                            return;
                        }
                    }
                    enqueue(frets, down & kFrets);
                }
                else if (!frets && (down & kStrums))
                    enqueue(down & kStrums, down & kStrums); // Open note.
                return;
            }

            // A guitar seat can still use touch after its device disconnects.
            if (down & kFrets)
                pending = (pending & ~kFrets) | (held & kFrets);
            if (down & kStrums)
            {
                enqueue(held & ~blocked & (kFrets | kStrums), down & kStrums);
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
                const Strike strike = strikes[first];
                buttons &= kExtras;
                if (lastButtons & strike.edges)
                {
                    // Repeated taps on a fret need a release between reads.
                    // Keep the other fingers of a sustained chord down.
                    buttons |= strike.buttons & kFrets & ~strike.edges;
                }
                else
                {
                    buttons |= strike.buttons;
                    first = (first + 1) % strikes.size();
                    --count;
                }
            }
            else if (gamepad)
            {
                // Only a fresh arrow press with no frets can play an open.
                buttons &= ~kStrums;
            }
            else
            {
                if (!(buttons & kFrets))
                    buttons |= pending & kFrets;
                pending &= ~kFrets;
            }
            lastButtons = buttons & (kFrets | kStrums);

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
