// These two leaf functions need only GPRs and regular guest RAM, so they can
// run without a disc image, a GPU, or a running guest scheduler.
#include "ps2_runtime_macros.h"
#include "ps2_recompiled_functions.h"

#include <array>
#include <cassert>
#include <cstring>

int main()
{
    R5900Context state{};
    auto *ctx = &state;
    std::array<uint8_t, 512> memory{};
    constexpr uint32_t resume = 0x103530u;
    SET_GPR_U32(ctx, 31, resume);

    for (int i = -100; i < 100; ++i)
    {
        SET_GPR_S32(ctx, 4, i);
        ModChan__Fi_0x1d2fc0(memory.data(), ctx, nullptr);
        assert(GPR_S32(ctx, 2) == (i % 3 + 3) % 3);
        assert(ctx->pc == resume && !ctx->in_delay_slot);
    }

    // Load the score from a performer in guest memory and convert it to int.
    constexpr uint32_t performer = 128;
    for (float score : {0.0f, 31415.75f, -252.39f, 1000000.0f})
    {
        SET_GPR_U32(ctx, 4, performer);
        std::memcpy(memory.data() + performer + 0x6c, &score, sizeof(score));
        GetScore__C9Performer_0x10f090(memory.data(), ctx, nullptr);
        assert(GPR_S32(ctx, 2) == static_cast<int32_t>(score));
        assert(ctx->pc == resume && !ctx->in_delay_slot);
    }
}
