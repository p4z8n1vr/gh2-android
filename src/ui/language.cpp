#include "ui/language.h"

#include <unordered_map>

namespace gh2::language
{
    // RndFont indexes 256 glyphs by byte. Our Russian captions contain
    // ASCII and the 33 pairs of Russian letters in Windows-1251.
    std::string guest(std::string_view utf8)
    {
        std::string bytes;
        bytes.reserve(utf8.size());
        for (size_t i = 0; i < utf8.size(); ++i)
        {
            const auto c = static_cast<unsigned char>(utf8[i]);
            if ((c == 0xd0 || c == 0xd1) && i + 1 < utf8.size())
            {
                const auto next = static_cast<unsigned char>(utf8[i + 1]);
                const unsigned cp = ((c & 31u) << 6) | (next & 63u);
                if (const auto code = russianByte(cp); (next & 0xc0) == 0x80 && code)
                {
                    bytes.push_back(static_cast<char>(code));
                    ++i;
                    continue;
                }
            }
            bytes.push_back(utf8[i]);
        }
        return bytes;
    }

    std::string label(std::string_view original)
    {
        if (current == Language::English)
            return std::string(original);
        struct Caption { const char *id, *ru; };
        static const std::unordered_map<std::string_view, Caption> labels = {
            {"PLAY SHOW", {"MULAI KONSER", "НАЧАТЬ КОНЦЕРТ"}},
            {"CHARACTER", {"KARAKTER", "ПЕРСОНАЖ"}},
            {"GUITAR", {"GITAR", "ГИТАРА"}},
            {"VENUE", {"PANGGUNG", "СЦЕНА"}},
            {"MODIFIERS", {"MODIFIKASI", "МОДИФИКАТОРЫ"}},
            {"SONG DEFAULTS: ", {"BAWAAN LAGU: ", "НАСТРОЙКИ ПЕСНИ: "}},
            {"RANDOM SONG", {"LAGU ACAK", "СЛУЧАЙНАЯ ПЕСНЯ"}},
            {"HIGH SCORES", {"SKOR TERBAIK", "РЕКОРДЫ"}},
            {"SPEED: ", {"TEMPO: ", "ТЕМП: "}},
            {"SPEED", {"TEMPO", "ТЕМП"}},
            {"INSTRUMENT: ", {"INSTRUMEN: ", "ИНСТРУМЕНТ: "}},
            {"BASS", {"BAS", "БАС"}},
            {"ARTIST", {"ARTIS", "ИСПОЛНИТЕЛЬ"}},
            {"TITLE", {"JUDUL", "НАЗВАНИЕ"}},
            {"UNKNOWN ARTIST", {"ARTIS TIDAK DIKETAHUI", "НЕИЗВЕСТНЫЙ ИСПОЛНИТЕЛЬ"}},
            {"UNKNOWN CHARTER", {"PEMBUAT CHART TIDAK DIKETAHUI", "АВТОР ПАРТИИ НЕИЗВЕСТЕН"}},
            {"UNKNOWN GENRE", {"GENRE TIDAK DIKETAHUI", "ЖАНР НЕ УКАЗАН"}},
            {"NO DIFFICULTY", {"LEVEL TIDAK TERSEDIA", "СЛОЖНОСТЬ НЕ УКАЗАНА"}},
            {"CHARTER", {"PEMBUAT CHART", "АВТОР ПАРТИИ"}},
            {"DIFFICULTY", {"LEVEL", "СЛОЖНОСТЬ"}},
            {"LENGTH", {"DURASI", "ДЛИТЕЛЬНОСТЬ"}},
            {"FAILED", {"GAGAL", "НЕУДАЧА"}},
            {"  FAILED", {"  GAGAL", "  НЕУДАЧА"}},
            {"ON", {"AKTIF", "ВКЛ."}},
            {"OFF", {"NONAKTIF", "ВЫКЛ."}},
            {"Game Settings", {"Setelan Game", "Настройки игры"}},
            {"Controllers", {"Kontroler", "Контроллеры"}},
            {"Settings", {"Setelan", "Настройки"}},
            {"GAME SETTINGS", {"SETELAN GAME", "НАСТРОЙКИ ИГРЫ"}},
            {"SETTINGS", {"SETELAN", "НАСТРОЙКИ"}},
            {"CONTROLLERS", {"KONTROLER", "КОНТРОЛЛЕРЫ"}},
            {"CALIBRATE LAG", {"KALIBRASI LATENSI", "КАЛИБРОВКА"}},
            {"LEFTY FLIP", {"MODE KIDAL", "ДЛЯ ЛЕВШЕЙ"}},
            {"PHOTO", {"FOTO", "ФОТО"}},
            {"PRACTICE", {"LATIHAN", "ТРЕНИРОВКА"}},
            {"STATS", {"STATISTIK", "СТАТИСТИКА"}},
            {"Speed", {"Tempo", "Темп"}},
            {"Best Hit", {"Terbaik", "Рекорд"}},
            {"Hit Percent", {"Akurasi", "Точность"}},
            {"Hit Notes", {"Not tepat", "Сыграно нот"}},
            {"RETURN", {"KEMBALI", "НАЗАД"}},
            {"NOTE SPEED", {"LAJU NOT", "СКОРОСТЬ НОТ"}},
            {"HWY LENGTH", {"JARAK NOT", "ДЛИНА ГРИФА"}},
            {"UNLOCK ALL OFF", {"BUKA SEMUA: NONAKTIF", "ОТКРЫТЬ ВСЁ: ВЫКЛ."}},
            {"UNLOCK ALL ON", {"BUKA SEMUA: AKTIF", "ОТКРЫТЬ ВСЁ: ВКЛ."}},
            {"METRONOME", {"METRONOM", "МЕТРОНОМ"}},
            {"NOTE CLICK", {"KLIK NOT", "ЗВУК НОТ"}},
            {"MISS MUTE", {"BISUKAN SAAT MELESET", "ГЛУШИТЬ ПРИ ОШИБКЕ"}},
            {"SOLO STEMS", {"SOLO INSTRUMEN", "ТОЛЬКО СВОЯ ПАРТИЯ"}},
            {"FULL", {"LENGKAP", "ПОДРОБНО"}},
            {"GRAPH", {"GRAFIK", "ГРАФИК"}},
            {"HD FONTS", {"HURUF HD", "ШРИФТЫ HD"}},
            {"LIGHTING", {"PENCAHAYAAN", "ОСВЕЩЕНИЕ"}},
            {"SCALE", {"SKALA", "МАСШТАБ"}},
            {"WIDESCREEN", {"LAYAR LEBAR", "ШИРОКИЙ ЭКРАН"}},
            {"AUTO", {"OTOMATIS", "АВТО"}},
            {"FORCE HIGH", {"TINGGI", "ВЫСОКАЯ"}},
            {"NEXT GEN", {"MODERN", "СОВРЕМЕННОЕ"}},
            {"LAST GEN", {"KLASIK", "КЛАССИЧЕСКОЕ"}},
            {"PERF", {"PERFORMA", "НАГРУЗКА"}},
            {"Audio set to %d ms.", {"Latensi audio diatur ke %d ms.", "Задержка звука: %d мс."}},
            {"Calibrate, or set Video and Audio so the note and the click land together.", {"Kalibrasikan audio dan video agar not muncul tepat saat klik terdengar.", "Выполните калибровку или настройте задержку изображения и звука так, чтобы нота совпадала со щелчком."}},
            {"How late your TV shows the picture.", {"Jeda sebelum gambar muncul di layar.", "Задержка вывода изображения на экран."}},
            {"How late your TV or speakers play the sound.", {"Jeda sebelum suara terdengar.", "Задержка воспроизведения звука."}},
            {"Strum up or down to change the offset.", {"Petik ke atas atau ke bawah untuk menyesuaikan latensi.", "Перемещайте клавишу боя вверх или вниз, чтобы изменить задержку."}},
            {"BACK", {"KEMBALI", "НАЗАД"}},
            {"REMAP", {"ATUR", "ИЗМЕНИТЬ"}},
            {"CANCEL", {"BATAL", "ОТМЕНА"}},
            {"HOLD", {"TAHAN", "УДЕРЖИВАЙТЕ"}},
            {"GREEN", {"HIJAU", "ЗЕЛЁНАЯ"}},
            {"RED", {"MERAH", "КРАСНАЯ"}},
            {"YELLOW", {"KUNING", "ЖЁЛТАЯ"}},
            {"BLUE", {"BIRU", "СИНЯЯ"}},
            {"ORANGE", {"ORANYE", "ОРАНЖЕВАЯ"}},
            {"STRUM UP", {"PETIK ATAS", "БОЙ ВВЕРХ"}},
            {"STRUM DOWN", {"PETIK BAWAH", "БОЙ ВНИЗ"}},
            {"TILT", {"MIRINGKAN", "НАКЛОН"}},
            {"RESET TO DEFAULT", {"PULIHKAN SETELAN", "СБРОСИТЬ НАСТРОЙКИ"}},
            {"MODE", {"MODE", "РЕЖИМ"}},
            {"KEYBOARD", {"KEYBOARD", "КЛАВИАТУРА"}},
            {"PAD", {"PAD", "ГЕЙМПАД"}},
            {"PRESS", {"TEKAN", "НАЖМИТЕ"}},
            {"NOT SET", {"BELUM DIATUR", "НЕ НАЗНАЧЕНО"}},
            {"WHAMMY", {"WHAMMY", "РЫЧАГ"}},
            {"FOLDER", {"FOLDER", "ПАПКА"}},
            {"GENRE", {"GENRE", "ЖАНР"}},
            {"AUDIO", {"AUDIO", "ЗВУК"}},
            {"VIDEO", {"VIDEO", "ВИДЕО"}},
            {"GAME", {"GAME", "ИГРА"}},
            {"Audio: %d ms", {"Audio: %d ms", "Звук: %d мс"}},
            {"Video: %d ms", {"Video: %d ms", "Видео: %d мс"}},
            {"FULL COMBO", {"FULL COMBO", "ПОЛНАЯ СЕРИЯ"}},
            {"E/M SPEED", {"E/M SPEED", "ТЕМП Л/С"}},
            {"H/X SPEED", {"H/X SPEED", "ТЕМП СЛ/Э"}},
        };
        const auto found = labels.find(original);
        if (found == labels.end())
            return std::string(original);
        return russian() ? guest(found->second.ru) : std::string(found->second.id);
    }

    void translateUi(std::string &script)
    {
        if (current == Language::English)
            return;
        // Only whole quoted captions in the port's own scripts. Leave commands,
        // comments, object paths, user data and strings from the disc alone.
        for (size_t at = 0; (at = script.find_first_of("\";", at)) != std::string::npos;)
        {
            if (script[at] == ';')
            {
                at = script.find('\n', at);
                if (at == std::string::npos)
                    return;
                continue;
            }
            const size_t begin = ++at;
            while (at < script.size() && script[at] != '"')
                at += script[at] == '\\' ? 2 : 1;
            if (at >= script.size())
                return;
            const std::string_view original(script.data() + begin, at - begin);
            const auto translated = label(original);
            if (translated != original)
                script.replace(begin, original.size(), translated);
            at = begin + translated.size() + 1;
        }
    }
}
