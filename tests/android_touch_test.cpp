#include "host/android_touch.h"

#include <cassert>

using namespace gh2;

int main()
{
    input::TouchButtons touch;
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    const auto read = [&](HostPad port = {}) {
        touch.applyTo(port);
        return port;
    };
    constexpr unsigned green = 1, red = 2, yellow = 4, blue = 8, orange = 16;
    constexpr unsigned up = 32, down = 64, star = 128, start = 256;

    // Menu presses stay latched until the SDL thread sees them.
    touch.set(green);
    touch.set(0);
    assert(touch.pollMenu(keys) && keys[SDL_SCANCODE_RETURN]);
    assert(!touch.pollMenu(keys));
    touch.set(red);
    assert(touch.pollMenu(keys) && keys[SDL_SCANCODE_ESCAPE]);

    // Enter a song holding a fret. A menu arrow is not a strum.
    touch.set(green | down);
    touch.setPlaying(true, false);
    assert(!touch.pollMenu(keys));
    assert(read().pressed == pad::kR2);
    touch.set(green);
    touch.set(green | yellow | down, .25f);
    touch.set(green | yellow, .25f);
    for (int frame = 0; frame < 8; ++frame)
        assert(!touch.pollMenu(keys));
    const HostPad first = read({.pressed = pad::kL2});
    assert(first.pressed == (pad::kL2 | pad::kR2 | pad::kTriangle | pad::kDown));
    assert(first.ly == 96);
    assert(read().pressed == (pad::kR2 | pad::kTriangle));
    assert(read().pressed == (pad::kR2 | pad::kTriangle));

    // Switching frets between reads cannot invent a chord. Each fast strum
    // must carry exactly the frets held when its arrow went down.
    touch.set(green);
    touch.set(red | up);
    touch.set(orange);
    touch.set(blue | orange | down);
    touch.set(0);
    assert(read().pressed == (pad::kCircle | pad::kUp));
    assert(read().pressed == (pad::kCross | pad::kSquare | pad::kDown));
    assert(read().pressed == 0);

    // Two down strums require two rising edges, even between polls.
    touch.set(red | down);
    touch.set(red);
    touch.set(red | down);
    touch.set(red);
    assert(read().pressed == (pad::kCircle | pad::kDown));
    assert(read().pressed == pad::kCircle);
    assert(read().pressed == (pad::kCircle | pad::kDown));
    assert(read().pressed == pad::kCircle);

    // Tap and release before a read. Whammy, Start and Star Power are
    // independent of the keyboard profile and of a held physical button.
    touch.set(yellow | star | start, 1);
    touch.set(0);
    const HostPad tap = read();
    assert(tap.pressed == (pad::kTriangle | pad::kSelect | pad::kStart) && tap.ly == 0);
    assert(read().pressed == 0 && read().ly == 128);
    touch.set(green | red | blue, .75f);
    const HostPad joypad = read({.joypad = true});
    assert(joypad.joypad && joypad.pressed == (pad::kL2 | pad::kL1 | pad::kR2) && joypad.ly == 32);
    touch.set(green | up, .5f);
    touch.set(-1);
    assert(read().pressed == 0 && read().ly == 128);

    // Holding a fret into pause cannot activate the menu. Pending strums
    // are discarded and the next press works immediately.
    touch.set(green | up);
    touch.setPlaying(false, false);
    assert(!touch.pollMenu(keys));
    touch.set(0);
    touch.set(red);
    keys = {};
    assert(touch.pollMenu(keys) && keys[SDL_SCANCODE_ESCAPE] && !keys[SDL_SCANCODE_RETURN]);
    touch.set(0);
    touch.setPlaying(true, true);
    const auto readPad = [&] { return read({.joypad = true}).pressed; };
    assert(readPad() == 0);

    // Native gamepad frets trigger notes on button-down, without a D-pad
    // pulse. All fingers of an unread chord must arrive in one sample.
    touch.set(green);
    touch.set(green | yellow);
    touch.set(green | yellow | orange);
    constexpr unsigned chord = pad::kL2 | pad::kR1 | pad::kCross;
    assert(readPad() == chord);
    assert(readPad() == chord);
    touch.set(green | yellow);
    touch.set(green | yellow | orange);
    assert(readPad() == (pad::kL2 | pad::kR1));
    assert(readPad() == chord);
    touch.set(0);
    assert(readPad() == 0);

    // Two fast taps on the same fret need a released sample between them.
    for (int i = 0; i < 2; ++i)
    {
        touch.set(red);
        touch.set(0);
    }
    assert(readPad() == pad::kL1);
    assert(readPad() == 0);
    assert(readPad() == pad::kL1);
    assert(readPad() == 0);

    touch.set(blue | down);
    assert(readPad() == pad::kR2);
    touch.set(down);
    assert(readPad() == 0);
    touch.set(0);
    touch.set(up);
    touch.set(0);
    assert(readPad() == pad::kUp);
    assert(readPad() == 0);

    touch.set(green);
    touch.set(-1);
    assert(readPad() == 0);
    touch.set(orange);
    touch.setPlaying(false, true);
    assert(!touch.pollMenu(keys));
    touch.set(0);
    touch.setPlaying(true, true);
    assert(readPad() == 0);
}
