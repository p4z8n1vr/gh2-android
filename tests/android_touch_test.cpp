#include "host/android_touch.h"

#include <cassert>

int main()
{
    gh2::input::TouchButtons buttons;
    std::array<bool, SDL_SCANCODE_COUNT> keys{};
    assert(!buttons.poll(keys, false));

    // A tap shorter than one frame should make exactly one menu choice.
    buttons.set(1);
    buttons.set(0);
    assert(buttons.poll(keys, false) && keys[SDL_SCANCODE_RETURN]);
    assert(!buttons.poll(keys, false));

    // Multiple frets, a strum and a physical key can be held together.
    keys = {};
    keys[SDL_SCANCODE_A] = true;
    buttons.set(1 | 2 | (1 << 6));
    assert(buttons.poll(keys, true));
    assert(keys[SDL_SCANCODE_A] && keys[SDL_SCANCODE_1] && keys[SDL_SCANCODE_2] && keys[SDL_SCANCODE_DOWN]);
    assert(!keys[SDL_SCANCODE_ESCAPE] && !keys[SDL_SCANCODE_RETURN]);

    keys = {};
    buttons.set(2);
    assert(buttons.poll(keys, true) && keys[SDL_SCANCODE_2] && !keys[SDL_SCANCODE_1]);
    buttons.set(-1);
    assert(!buttons.poll(keys, true));
    buttons.set(2);
    assert(buttons.poll(keys, false) && keys[SDL_SCANCODE_ESCAPE]);
    buttons.set(1 << 8);
    buttons.set(-1);
    assert(!buttons.poll(keys, false));
}
