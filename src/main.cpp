// SDLActivity starts this entry point in the private game process.
#include "disc/disc.h"
#include "host/log.h"
#include "host/song_log.h"
#include "host/vulkan_frontend.h"
#include "settings/settings.h"
#include "ui/fast_boot.h"
#include "ps2_runtime.h"
#include "runtime/ps2_disc_image.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{
    void closeLog()
    {
        gh2::song_log::quit();
        gh2::log::closed();
    }

    int fail(const std::string &message)
    {
        std::cerr << message << std::endl;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Guitar Hero 2", message.c_str(), nullptr);
        return 1;
    }
}

int main(int argc, char *argv[])
{
    const char *files = SDL_GetAndroidInternalStoragePath();
    if (!files || chdir(files) != 0 || setenv("TMPDIR", files, 1) != 0)
        return fail("Could not open private storage.");
    gh2::settings::useDataDir(files);
    gh2::log::open(gh2::settings::userDataPath("GHClassic.log"));
    std::atexit(closeLog);
    gh2::log::system();

    std::filesystem::path discPath;
    gh2::RenderSize renderSize;
    bool fastBoot = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--fast-boot")
            fastBoot = true;
        else if (arg == "--720p")
        {
            renderSize.mode = gh2::RenderSize::kHeight;
            renderSize.height = 720;
        }
        else if (arg.starts_with('/') && discPath.empty())
            discPath = arg;
        else
            return fail("Invalid launcher arguments.");
    }
    if (discPath.empty())
        return fail("Import a Guitar Hero II (USA, PS2) disc from the launcher.");
    if (gh2::settings::get(gh2::settings::kFastBoot) != fastBoot)
        gh2::settings::set(gh2::settings::kFastBoot, fastBoot);
    if (fastBoot)
        gh2::fast_boot::enable();
    std::cerr << "[settings] " << gh2::settings::describe() << std::endl;

    std::string why;
    const std::vector<uint8_t> elf = gh2::disc::bootElf(discPath, why);
    if (elf.empty())
        return fail("Could not load the imported game disc. " + why);

    // SDLActivity's Java-created thread has a small stack.
    auto instance = std::make_unique<PS2Runtime>();
    PS2Runtime &runtime = *instance;
    runtime.setHostFrontend(std::make_unique<gh2::VulkanFrontend>(renderSize));
    if (!runtime.initialize("Guitar Hero 2"))
        return fail("Guitar Hero 2 could not open its window. It needs a GPU with Vulkan.");

    // The disc serves cdrom0: in place of the ELF's directory.
    PS2Runtime::IoPaths discPaths = PS2Runtime::getIoPaths();
    discPaths.cdImage = discPath;
    PS2Runtime::setIoPaths(discPaths);
    if (!ps2ConfiguredDisc())
        return fail("could not open " + discPath.string());

    // loadELF takes a file, so the executable goes through a temporary one.
    const std::filesystem::path elfPath =
        std::filesystem::temp_directory_path() / ("gh2-" + std::to_string(std::random_device()()) + ".elf");
    {
        std::ofstream out(elfPath, std::ios::binary);
        out.write(reinterpret_cast<const char *>(elf.data()), static_cast<std::streamsize>(elf.size()));
    }
    const bool loaded = runtime.loadELF(elfPath.string());
    std::error_code removeError;
    std::filesystem::remove(elfPath, removeError);
    if (!loaded)
        return fail("could not load the executable from " + discPath.string());

    runtime.run();

    closeLog();
    std::cout.flush();
    std::cerr.flush();
    return 0;
}
