#include "host/android_touch.h"

#include <cassert>

int main()
{
    gh2::input::TouchButtons buttons;
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    float whammy = 0;
    assert(!buttons.poll(keys, false, whammy));

    // A tap shorter than one frame should make exactly one menu choice.
    buttons.set(1);
    buttons.set(0);
    assert(buttons.poll(keys, false, whammy) && keys[SDL_SCANCODE_RETURN]);
    assert(!buttons.poll(keys, false, whammy));

    // Multiple frets, a strum and a physical key can be held together.
    keys = {};
    keys[SDL_SCANCODE_A] = true;
    buttons.set(1 | 2 | (1 << 6));
    assert(buttons.poll(keys, true, whammy));
    assert(keys[SDL_SCANCODE_A] && keys[SDL_SCANCODE_1] && keys[SDL_SCANCODE_2] && keys[SDL_SCANCODE_DOWN]);
    assert(!keys[SDL_SCANCODE_ESCAPE] && !keys[SDL_SCANCODE_RETURN]);

    keys = {};
    buttons.set(2);
    assert(buttons.poll(keys, true, whammy) && keys[SDL_SCANCODE_2] && !keys[SDL_SCANCODE_1]);
    buttons.set(-1);
    assert(!buttons.poll(keys, true, whammy));
    buttons.set(2);
    assert(buttons.poll(keys, false, whammy) && keys[SDL_SCANCODE_ESCAPE]);
    buttons.set(1 << 8);
    buttons.set(-1);
    assert(!buttons.poll(keys, false, whammy));

    // A held fret survives a continuous whammy sweep. A tap between
    // polls reaches the guitar once, and pause/cancel clears the axis.
    keys = {};
    buttons.set(1, 0.25f);
    assert(buttons.poll(keys, true, whammy) && whammy == 0.25f && keys[SDL_SCANCODE_1]);
    buttons.set(1, 0.75f);
    assert(buttons.poll(keys, true, whammy) && whammy == 0.75f);
    assert(buttons.poll(keys, true, whammy) && whammy == 0.75f);
    buttons.set(1, 0.5f);
    assert(buttons.poll(keys, true, whammy) && whammy == 0.5f);
    buttons.set(0, 1);
    buttons.set(0);
    assert(buttons.poll(keys, true, whammy) && whammy == 1);
    assert(!buttons.poll(keys, true, whammy) && whammy == 0);
    buttons.set(0, 1);
    assert(!buttons.poll(keys, false, whammy) && whammy == 0);
    buttons.set(-1);
    assert(!buttons.poll(keys, true, whammy) && whammy == 0);
}
