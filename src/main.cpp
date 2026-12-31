// SDLActivity starts this entry point in the private game process.
#include "disc/disc.h"
#include "host/boot_picture.h"
#include "host/log.h"
#include "host/song_log.h"
#include "host/frontend.h"
#include "settings/settings.h"
#include "ui/fast_boot.h"
#include "ui/language.h"
#include "ps2_runtime.h"
#include "runtime/ps2_disc_image.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <unistd.h>

#include <algorithm>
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
    using gh2::language::text;

    std::filesystem::path root, discPath, driver;
    std::string nativeDir;
    gh2::RenderSize renderSize;
    auto renderer = gh2::Renderer::Auto;
    bool fastBoot = false, vsync = true, widescreen = true;
    bool fxaa = false, taa = false;
    int upscaling = 0, aaQuality = 1, fsrQuality = 1;
    int fps = 60, samples = 4, anisotropy = 1, overlay = 0;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--language" && i + 1 < argc)
            gh2::language::select(argv[++i]);
        else if (arg == "--fast-boot")
            fastBoot = true;
        else if (arg == "--no-vsync")
            vsync = false;
        else if (arg == "--classic-aspect")
            widescreen = false;
        else if (arg == "--data" && i + 1 < argc)
            root = argv[++i];
        else if (arg == "--renderer" && i + 1 < argc)
        {
            const std::string choice = argv[++i];
            if (choice == "auto")
                renderer = gh2::Renderer::Auto;
            else if (choice == "vulkan")
                renderer = gh2::Renderer::Vulkan;
            else if (choice == "opengl")
                renderer = gh2::Renderer::OpenGL;
            else
                return fail(text("Unknown renderer.", "Renderer tidak dikenali.",
                                 "Неизвестный графический API.",
                                 "Motor gráfico desconocido.",
                                 "रेंडरर की पहचान नहीं हो सकी।",
                                 "Moteur de rendu inconnu."));
        }
        else if (arg == "--driver" && i + 2 < argc)
        {
            nativeDir = argv[++i];
            driver = argv[++i];
        }
        else if (arg == "--fps" && i + 1 < argc)
            fps = std::clamp(std::atoi(argv[++i]), 30, 120);
        else if (arg == "--msaa" && i + 1 < argc)
            samples = std::clamp(std::atoi(argv[++i]), 1, 8);
        else if (arg == "--fxaa")
            fxaa = true;
        else if (arg == "--taa")
            taa = true;
        else if (arg == "--aa-quality" && i + 1 < argc)
            aaQuality = std::clamp(std::atoi(argv[++i]), 0, 2);
        else if (arg == "--fsr" || arg == "--fsr2")
            upscaling = arg == "--fsr" ? 1 : 2;
        else if (arg == "--fsr-quality" && i + 1 < argc)
            fsrQuality = std::clamp(std::atoi(argv[++i]), 0, 3);
        else if (arg == "--anisotropy" && i + 1 < argc)
            anisotropy = std::clamp(std::atoi(argv[++i]), 1, 16);
        else if (arg == "--overlay" && i + 1 < argc)
            overlay = std::clamp(std::atoi(argv[++i]), 0, 3);
        else if (arg == "--height" && i + 1 < argc)
        {
            const int height = std::atoi(argv[++i]);
            if (height > 0)
            {
                renderSize.mode = gh2::RenderSize::kHeight;
                renderSize.height = std::clamp(height, 480, 1440);
            }
        }
        else if (arg.starts_with('/') && discPath.empty())
            discPath = arg;
        else
            return fail(text("Invalid launcher arguments.", "Parameter peluncuran tidak valid.",
                             "Недопустимые параметры запуска.",
                             "Los parámetros de inicio no son válidos.",
                             "लॉन्चर के पैरामीटर अमान्य हैं।",
                             "Les paramètres de lancement sont incorrects."));
    }
    SDL_SetHint(SDL_HINT_PREFERRED_LOCALES, text("en_US", "id_ID", "ru_RU", "es_ES", "hi_IN", "fr_FR"));
    const char *privateDir = SDL_GetAndroidInternalStoragePath();
    if (!privateDir || setenv("TMPDIR", privateDir, 1) != 0)
        return fail(text("Could not open private storage.", "Penyimpanan aplikasi tidak dapat diakses.",
                         "Не удалось открыть хранилище приложения.",
                         "No se pudo acceder al almacenamiento privado de la aplicación.",
                         "ऐप का निजी स्टोरेज नहीं खुल सका।",
                         "Impossible d’accéder au stockage privé de l’application."));
    if (discPath.empty())
        return fail(text("Select a Guitar Hero II (USA, PS2) disc in the launcher.",
                         "Pilih file Guitar Hero II versi AS untuk PS2 di launcher.",
                         "Выберите образ диска Guitar Hero II для PS2 (США) в меню запуска.",
                         "Seleccione en el lanzador la imagen de la edición estadounidense de Guitar Hero II para PS2.",
                         "लॉन्चर में Guitar Hero II के अमेरिकी PS2 संस्करण की डिस्क इमेज चुनें।",
                         "Dans le lanceur, sélectionnez l’image disque de l’édition américaine de Guitar Hero II sur PS2."));
    if (!root.is_absolute() || chdir(root.c_str()) != 0 || access(root.c_str(), W_OK) != 0)
        return fail(text("Cannot open the GH2 folder. Check All files access and try again.",
                         "Folder GH2 tidak dapat dibuka. Periksa izin akses semua file, lalu coba lagi.",
                         "Не удалось открыть папку GH2. Проверьте разрешение на доступ ко всем файлам.",
                         "No se pudo abrir la carpeta GH2. Compruebe el permiso de acceso a todos los archivos.",
                         "GH2 फ़ोल्डर नहीं खुल सका। सभी फ़ाइलों के ऐक्सेस की अनुमति जाँचें।",
                         "Impossible d’ouvrir le dossier GH2. Vérifiez l’autorisation d’accès à tous les fichiers, puis réessayez."));

    gh2::settings::useDataDir(root.string());
    gh2::log::open(gh2::settings::userDataPath("GHClassic.log"));
    std::atexit(closeLog);
    gh2::log::system();

    if (renderer != gh2::Renderer::OpenGL && !driver.empty())
    {
        // Keep the module loaded for the lifetime of the game's process.
        // SDL must use the same vkGetInstanceProcAddr for every recreated surface.
        constexpr const char *module = "libgh2vulkan.so";
        auto *loader = SDL_LoadObject(module);
        using Open = bool (*)(const char *, const char *, const char *);
        const auto open = loader ? reinterpret_cast<Open>(SDL_LoadFunction(loader, "gh2OpenVulkan")) : nullptr;
        const auto directory = driver.parent_path().string() + "/";
        if (!open || !open(nativeDir.c_str(), directory.c_str(), driver.filename().c_str()) ||
            !SDL_SetHint(SDL_HINT_VULKAN_LIBRARY, module))
        {
            if (renderer == gh2::Renderer::Vulkan)
                return fail(text("Custom Vulkan driver failed to load. Select System driver in the launcher.",
                                 "Gagal memuat driver Vulkan kustom. Pilih driver bawaan di launcher.",
                                 "Не удалось загрузить драйвер Vulkan. Выберите системный драйвер в настройках.",
                                 "No se pudo cargar el controlador de Vulkan. Seleccione el controlador del sistema.",
                                 "कस्टम Vulkan ड्राइवर लोड नहीं हो सका। लॉन्चर में सिस्टम ड्राइवर चुनें।",
                                 "Impossible de charger le pilote Vulkan personnalisé. Sélectionnez le pilote système dans le lanceur."));
            std::cerr << "[video] Custom driver unavailable, trying system Vulkan" << std::endl;
        }
    }
    const auto apply = [](gh2::settings::Key key, int value) {
        if (gh2::settings::get(key) != value)
            gh2::settings::set(key, value);
    };
    apply(gh2::settings::kFrameRateCap, fps);
    apply(gh2::settings::kPerfOverlay, overlay);
    apply(gh2::settings::kVsync, vsync);
    apply(gh2::settings::kWidescreen, widescreen);
    // Temporal upscaling performs its own AA, including for direct launches.
    if (upscaling == 2)
    {
        fxaa = taa = false;
        samples = 1;
    }
    apply(gh2::settings::kMsaa, fxaa || taa ? 1 : samples);
    apply(gh2::settings::kFxaa, fxaa && !taa);
    apply(gh2::settings::kTemporalAa, taa);
    apply(gh2::settings::kAaQuality, aaQuality);
    apply(gh2::settings::kFsr, upscaling);
    apply(gh2::settings::kFsrQuality, fsrQuality);
    apply(gh2::settings::kAnisotropy, anisotropy);
    apply(gh2::settings::kFastBoot, fastBoot);
    if (fastBoot)
        gh2::fast_boot::enable();
    std::cerr << "[settings] " << gh2::settings::describe() << std::endl;

    std::string why;
    const std::vector<uint8_t> elf = gh2::disc::bootElf(discPath, why);
    if (elf.empty())
        return fail(text("Could not load the imported game disc. ", "Gagal memuat file game. ",
                         "Не удалось загрузить образ диска. ",
                         "No se pudo cargar la imagen de disco. ",
                         "आयात की गई डिस्क इमेज लोड नहीं हो सकी। ",
                         "Impossible de charger l’image disque importée. ") + why);

    // SDLActivity's Java-created thread has a small stack.
    auto instance = std::make_unique<PS2Runtime>();
    PS2Runtime &runtime = *instance;
    gh2::boot_picture::selectDisc(discPath);
    runtime.setHostFrontend(gh2::frontend(renderer, renderSize));
    if (!runtime.initialize("Guitar Hero 2"))
        return fail(text("Could not start the selected renderer. Check GHClassic.log or change Graphics → Renderer.",
                         "Renderer gagal dijalankan. Periksa GHClassic.log atau pilih renderer lain di Grafis → Renderer.",
                         "Не удалось запустить графический API. Проверьте GHClassic.log или измените настройки графики.",
                         "No se pudo iniciar el motor gráfico. Consulte GHClassic.log o cambie el motor en Ajustes.",
                         "चुना गया रेंडरर शुरू नहीं हो सका। GHClassic.log जाँचें या ग्राफ़िक्स सेटिंग में रेंडरर बदलें।",
                         "Impossible de démarrer le moteur de rendu sélectionné. Consultez GHClassic.log ou changez de moteur dans les paramètres."));

    // The disc serves cdrom0: in place of the ELF's directory.
    PS2Runtime::IoPaths discPaths = PS2Runtime::getIoPaths();
    discPaths.cdImage = discPath;
    PS2Runtime::setIoPaths(discPaths);
    if (!ps2ConfiguredDisc())
        return fail(text("Could not open ", "Gagal membuka ",
                         "Не удалось открыть ",
                         "No se pudo abrir ",
                         "यह फ़ाइल नहीं खुल सकी: ",
                         "Impossible d’ouvrir le fichier suivant : ") + discPath.string());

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
        return fail(text("Could not load the executable from ", "Gagal memuat program dari ",
                         "Не удалось загрузить исполняемый файл из ",
                         "No se pudo cargar el ejecutable de ",
                         "यहाँ से प्रोग्राम लोड नहीं हो सका: ",
                         "Impossible de charger le programme à partir du fichier suivant : ") + discPath.string());

    runtime.run();

    closeLog();
    std::cout.flush();
    std::cerr.flush();
    return 0;
}
