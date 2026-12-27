// Link the APK's generated objects, dispatch table and EE/IOP runtime.
// Stop at archive loading, before any of the actual game data is needed.
#include "addresses.h"
#include "disc/ark.h"
#include "guest.h"
#include "host/android_touch.h"
#include "Stubs/Pad.h"
#include <jni.h>
#include "ps2_runtime_macros.h"
#include "ps2_recompiled_functions.h"
#include "runtime/ps2_disc_image.h"
#include "script.h"
#include "ui/language.h"
#include "ui/locale.h"

#include <array>
#include <cassert>
#include <chrono>
#include <cstring>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

extern "C" void Java_com_p4z8n1vr_gh2_TouchControls_setButtons(JNIEnv *, jobject, jint, jfloat);

// Exercise the APK's JNI input and the runtime's real scePadRead without
// rendering any venue frames or polling SDL between taps.
static void checkTouchPort()
{
    using namespace gh2;
    R5900Context state{};
    auto *ctx = &state;
    std::array<uint8_t, 512> ram{};
    constexpr uint32_t data = 128;
    SET_GPR_U32(ctx, 6, data);
    ps2_stubs::scePadPortOpen(ram.data(), ctx, nullptr);
    assert(GPR_U32(ctx, 2) == 1);
    SET_GPR_U32(ctx, 6, 1);
    ps2_stubs::scePadSetMainMode(ram.data(), ctx, nullptr);
    SET_GPR_U32(ctx, 6, data);
    auto send = [](int bits, float whammy = 0) {
        Java_com_p4z8n1vr_gh2_TouchControls_setButtons(nullptr, nullptr, bits, whammy);
    };
    auto check = [&](uint16_t bits, int ly = 128) {
        const HostPad port = input::readGamePad(0);
        ps2_stubs::setPadOverrideState(input::libpadButtons(port), port.lx, port.ly, port.rx, port.ry);
        ps2_stubs::scePadRead(ram.data(), ctx, nullptr);
        assert(GPR_U32(ctx, 2) == 1 && ram[data + 1] == 0x73);
        const uint16_t pressed = static_cast<uint16_t>(~(ram[data + 2] | (ram[data + 3] << 8)));
        assert(pressed == bits && ram[data + 7] == ly);
    };
    check(pad::kLeft); // Menus still see a guitar.
    songScreen(SongScreen::kPlaying);
    assert(seatPad(0));
    check(0); // Releasing D-Left identifies a DualShock before the first note.
    send(1);
    check(pad::kL2);
    send(1 | 4, .5f);
    send(2);
    send(2 | 8);
    send(2 | 8 | 16);
    send(0);
    assert(input::readGamePad(1).pressed == 0);
    assert(hostPad().pressed == 0);
    check(pad::kL2 | pad::kR1, 64);
    check(pad::kL1 | pad::kR2 | pad::kCross);
    check(0);
    send(16);
    check(pad::kCross);
    check(pad::kCross);
    send(0);
    send(16);
    check(0);
    check(pad::kCross);
    send(-1);
    check(0);
    songScreen(SongScreen::kOther);
    check(pad::kLeft);
    ps2_stubs::scePadPortClose(ram.data(), ctx, nullptr);
    ps2_stubs::clearPadOverrideState();
    std::cout << "ARM64 touch to libpad passed" << std::endl;
}

static void checkLeafFunctions()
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

namespace
{
    struct Headless final : PS2Runtime::HostFrontend
    {
        bool initialize(PS2Runtime &, const char *) override { return true; }
        bool frame(PS2Runtime &) override
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            return true;
        }
        void shutdown(PS2Runtime &) override {}
    };

    bool withImage = false;
    bool reached = false;
    uint32_t archive = 0;

    // At this point DataInit has run. Use the game's parser and localization
    // function with a fresh guest symbol, including the port's own menu tokens.
    void checkLocale(uint8_t *ram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const auto &addresses = gh2::kSlus21447;
        const R5900Context saved = *ctx;
        const auto check = [&](const char *token, const char *expected) {
            const uint32_t symbol = gh2::script::symbol(ram, ctx, runtime, token);
            const uint32_t result = runtime->callGuestFunction(
                ram, ctx, addresses.localeLocalize, {addresses.theLocale, symbol, 0u});
            assert(result && std::strcmp(reinterpret_cast<const char *>(getMemPtr(ram, result)), expected) == 0);
        };
        std::string script = R"(; "OFF"
            {title.lbl set_localized "SETTINGS"} {obj find "SETTINGS.lbl"})";
        const auto original = script;
        gh2::language::translateUi(script);
        if (gh2::language::indonesian)
        {
            assert(script == R"(; "OFF"
            {title.lbl set_localized "SETELAN"} {obj find "SETTINGS.lbl"})");
            check("QUICK_PLAY", "MAIN CEPAT");
            check("ghc_profile_change", "GANTI PROFIL");
            check("pause_quit", "KELUAR");
            check("status_progress", "(%i DARI %i LAGU)");
            check("song_header_gh2_store", "Lagu Bonus");
            check("end_wankery", "Aksi penutup");
        }
        else
        {
            assert(script == original);
            check("mc_title_error", "save file error");
        }
        *ctx = saved;
        std::cout << "ARM64 locale passed (" << gh2::language::text("en", "id") << ")" << std::endl;
    }

    // Archive::Read after the game's _start, static constructors, main,
    // IOPandCDInit, FileInit and DataInit.
    void onArchiveRead(uint8_t *ram, R5900Context *ctx, PS2Runtime *runtime)
    {
        assert(ctx->pc == 0x2ac8e8 && GPR_U32(ctx, 31) == 0x2ac600);
        archive = GPR_U32(ctx, 4);
        assert(archive && archive < PS2_RAM_SIZE - 0x40);
        checkLocale(ram, ctx, runtime);
        if (withImage)
            return Read__7Archive_0x2ac8e8(ram, ctx, runtime);
        reached = true;
        runtime->requestStop();
    }

    // InitSystem follows ArchiveInit. Compare the guest's STLport vectors
    // with the disc bytes independently of the host's parsed archive index.
    void afterArchive(uint8_t *ram, R5900Context *ctx, PS2Runtime *runtime)
    {
        assert(ctx->pc == 0x2a8038 && GPR_U32(ctx, 31) == 0x2a83d8);
        assert(withImage && archive);
        const auto word = [ram](uint32_t at) { return gh2::load<uint32_t>(ram, at); };
        auto *disc = ps2ConfiguredDisc();
        DiscImage::Extent header;
        assert(disc && disc->find("GEN/MAIN.HDR", header) && header.size <= 32u * 1024u * 1024u);
        std::vector<uint8_t> data(header.size);
        assert(disc->readExtent(header, 0, data.data(), data.size()) == data.size());
        size_t at = 0;
        const auto next = [&] {
            uint32_t value;
            assert(at + sizeof(value) <= data.size());
            std::memcpy(&value, data.data() + at, sizeof(value));
            at += sizeof(value);
            return value;
        };
        assert(next() == 3);
        assert(next() == word(archive));
        const auto parts = next();
        const uint32_t sizes = word(archive + 4);
        assert(sizes && parts && word(archive + 8) == sizes + 4ull * parts);
        for (uint32_t i = 0; i < parts; ++i)
            assert(word(sizes + 4 * i) == next());
        const auto strings = next();
        at += strings;
        const auto slots = next();
        at += 4ull * slots;
        const auto entries = next();
        const uint32_t start = word(archive + 0x14);
        const auto bytes = 20ull * entries;
        assert(entries && start && start + bytes <= PS2_RAM_SIZE && at + bytes <= data.size());
        assert(word(archive + 0x18) == start + bytes);
        assert(std::memcmp(ram + start, data.data() + at, bytes) == 0);
        std::cout << "Guest archive matches " << entries << " file records" << std::endl;
        reached = true;
        runtime->requestStop();
    }
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3)
        return 2;
    checkTouchPort();
    checkLeafFunctions();
    unsigned populated = 0;
    for (uint32_t i = 0; i < g_ps2RecompiledFunctionTableSlotCount; ++i)
        if (g_ps2RecompiledFunctionTable[i])
            ++populated;
    assert(populated == 229160);

    auto runtime = std::make_unique<PS2Runtime>();
    runtime->setHostFrontend(std::make_unique<Headless>());
    assert(runtime->initialize());
    withImage = argc == 3;
    if (withImage)
    {
        auto paths = PS2Runtime::getIoPaths();
        paths.cdImage = argv[2];
        PS2Runtime::setIoPaths(paths);
    }
    assert(runtime->loadELF(argv[1]));
    if (withImage)
        gh2::ark::install(*runtime, gh2::kSlus21447);
    assert(runtime->cpu().pc == gh2::kSlus21447.entry);
    assert(runtime->lookupFunction(runtime->cpu().pc) == _start_0x100bf0);
    assert(runtime->lookupFunction(0x100000) == ps2_main_0x100000);
    assert(runtime->lookupFunction(0x2ac8e8) == Read__7Archive_0x2ac8e8);
    // The disc-free run covers Indonesian. The disc run checks English fallback.
    gh2::language::indonesian = !withImage;
    gh2::script::install(*runtime, gh2::kSlus21447);
    gh2::installLocale(*runtime, gh2::kSlus21447);
    assert(runtime->replaceFunction(0x2ac8e8, onArchiveRead));
    assert(runtime->replaceFunction(0x2a8038, afterArchive));
    runtime->run();
    assert(reached);
    std::cout << "ARM64 boot passed with " << populated << " entries, "
              << (withImage ? "read test archive from " : "reached Archive::Read")
              << (withImage ? argv[2] : "") << std::endl;
}
