#include "ui/language.h"

#include <unordered_map>

namespace gh2::language
{
    // RndFont indexes 256 glyphs by byte. Spanish text fits Latin-1,
    // while Russian uses the Cyrillic subset of Windows-1251.
    std::string guest(std::string_view utf8)
    {
        if (!russian() && current != Language::Spanish)
            return std::string(utf8);
        std::string bytes;
        bytes.reserve(utf8.size());
        for (size_t i = 0; i < utf8.size(); ++i)
        {
            const auto c = static_cast<unsigned char>(utf8[i]);
            const bool lead = russian() ? c == 0xd0 || c == 0xd1 : c == 0xc2 || c == 0xc3;
            if (lead && i + 1 < utf8.size())
            {
                const auto next = static_cast<unsigned char>(utf8[i + 1]);
                const unsigned cp = ((c & 31u) << 6) | (next & 63u);
                const auto code = russian() ? russianByte(cp) : static_cast<unsigned char>(cp);
                if ((next & 0xc0) == 0x80 && code)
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
        struct Caption { const char *id, *ru, *es; };
        static const std::unordered_map<std::string_view, Caption> labels = {
            {"PLAY SHOW", {"MULAI KONSER", "НАЧАТЬ КОНЦЕРТ", "INICIAR CONCIERTO"}},
            {"CHARACTER", {"KARAKTER", "ПЕРСОНАЖ", "PERSONAJE"}},
            {"GUITAR", {"GITAR", "ГИТАРА", "GUITARRA"}},
            {"VENUE", {"PANGGUNG", "СЦЕНА", "ESCENARIO"}},
            {"MODIFIERS", {"MODIFIKASI", "МОДИФИКАТОРЫ", "MODIFICADORES"}},
            {"SONG DEFAULTS: ", {"BAWAAN LAGU: ", "НАСТРОЙКИ ПЕСНИ: ", "REPARTO ORIGINAL: "}},
            {"RANDOM SONG", {"LAGU ACAK", "СЛУЧАЙНАЯ ПЕСНЯ", "CANCIÓN AL AZAR"}},
            {"HIGH SCORES", {"SKOR TERBAIK", "РЕКОРДЫ", "RÉCORDS"}},
            {"SPEED: ", {"TEMPO: ", "ТЕМП: ", "VELOCIDAD: "}},
            {"SPEED", {"TEMPO", "ТЕМП", "VELOCIDAD"}},
            {"INSTRUMENT: ", {"INSTRUMEN: ", "ИНСТРУМЕНТ: ", "INSTRUMENTO: "}},
            {"BASS", {"BAS", "БАС", "BAJO"}},
            {"ARTIST", {"ARTIS", "ИСПОЛНИТЕЛЬ", "ARTISTA"}},
            {"TITLE", {"JUDUL", "НАЗВАНИЕ", "TÍTULO"}},
            {"UNKNOWN ARTIST", {"ARTIS TIDAK DIKETAHUI", "НЕИЗВЕСТНЫЙ ИСПОЛНИТЕЛЬ", "ARTISTA DESCONOCIDO"}},
            {"UNKNOWN CHARTER", {"PEMBUAT CHART TIDAK DIKETAHUI", "АВТОР ПАРТИИ НЕИЗВЕСТЕН", "AUTOR DESCONOCIDO"}},
            {"UNKNOWN GENRE", {"GENRE TIDAK DIKETAHUI", "ЖАНР НЕ УКАЗАН", "GÉNERO SIN ESPECIFICAR"}},
            {"NO DIFFICULTY", {"LEVEL TIDAK TERSEDIA", "СЛОЖНОСТЬ НЕ УКАЗАНА", "SIN DIFICULTAD"}},
            {"CHARTER", {"PEMBUAT CHART", "АВТОР ПАРТИИ", "AUTOR DE LA PARTITURA"}},
            {"DIFFICULTY", {"LEVEL", "СЛОЖНОСТЬ", "DIFICULTAD"}},
            {"LENGTH", {"DURASI", "ДЛИТЕЛЬНОСТЬ", "DURACIÓN"}},
            {"FAILED", {"GAGAL", "НЕУДАЧА", "SIN COMPLETAR"}},
            {"  FAILED", {"  GAGAL", "  НЕУДАЧА", "  SIN COMPLETAR"}},
            {"ON", {"AKTIF", "ВКЛ.", "SÍ"}},
            {"OFF", {"NONAKTIF", "ВЫКЛ.", "NO"}},
            {"Game Settings", {"Setelan Game", "Настройки игры", "Ajustes del juego"}},
            {"Controllers", {"Kontroler", "Контроллеры", "Mandos"}},
            {"Settings", {"Setelan", "Настройки", "Ajustes"}},
            {"GAME SETTINGS", {"SETELAN GAME", "НАСТРОЙКИ ИГРЫ", "AJUSTES DEL JUEGO"}},
            {"SETTINGS", {"SETELAN", "НАСТРОЙКИ", "AJUSTES"}},
            {"CONTROLLERS", {"KONTROLER", "КОНТРОЛЛЕРЫ", "MANDOS"}},
            {"CALIBRATE LAG", {"KALIBRASI LATENSI", "КАЛИБРОВКА", "CALIBRAR RETARDO"}},
            {"LEFTY FLIP", {"MODE KIDAL", "ДЛЯ ЛЕВШЕЙ", "MODO ZURDO"}},
            {"PHOTO", {"FOTO", "ФОТО", "FOTO"}},
            {"PRACTICE", {"LATIHAN", "ТРЕНИРОВКА", "PRÁCTICA"}},
            {"STATS", {"STATISTIK", "СТАТИСТИКА", "ESTADÍSTICAS"}},
            {"Speed", {"Tempo", "Темп", "Velocidad"}},
            {"Best Hit", {"Terbaik", "Рекорд", "Mejor marca"}},
            {"Hit Percent", {"Akurasi", "Точность", "Precisión"}},
            {"Hit Notes", {"Not tepat", "Сыграно нот", "Notas acertadas"}},
            {"RETURN", {"KEMBALI", "НАЗАД", "VOLVER"}},
            {"NOTE SPEED", {"LAJU NOT", "СКОРОСТЬ НОТ", "VELOCIDAD DE NOTAS"}},
            {"HWY LENGTH", {"JARAK NOT", "ДЛИНА ГРИФА", "LONGITUD DEL MÁSTIL"}},
            {"UNLOCK ALL OFF", {"BUKA SEMUA: NONAKTIF", "ОТКРЫТЬ ВСЁ: ВЫКЛ.", "DESBLOQUEAR TODO: NO"}},
            {"UNLOCK ALL ON", {"BUKA SEMUA: AKTIF", "ОТКРЫТЬ ВСЁ: ВКЛ.", "DESBLOQUEAR TODO: SÍ"}},
            {"METRONOME", {"METRONOM", "МЕТРОНОМ", "METRÓNOMO"}},
            {"NOTE CLICK", {"KLIK NOT", "ЗВУК НОТ", "SONIDO DE NOTAS"}},
            {"MISS MUTE", {"BISUKAN SAAT MELESET", "ГЛУШИТЬ ПРИ ОШИБКЕ", "SILENCIAR AL FALLAR"}},
            {"SOLO STEMS", {"SOLO INSTRUMEN", "ТОЛЬКО СВОЯ ПАРТИЯ", "SOLO MI PISTA"}},
            {"FULL", {"LENGKAP", "ПОДРОБНО", "COMPLETO"}},
            {"GRAPH", {"GRAFIK", "ГРАФИК", "GRÁFICO"}},
            {"HD FONTS", {"HURUF HD", "ШРИФТЫ HD", "FUENTES HD"}},
            {"LIGHTING", {"PENCAHAYAAN", "ОСВЕЩЕНИЕ", "ILUMINACIÓN"}},
            {"SCALE", {"SKALA", "МАСШТАБ", "ESCALA"}},
            {"WIDESCREEN", {"LAYAR LEBAR", "ШИРОКИЙ ЭКРАН", "PANTALLA PANORÁMICA"}},
            {"AUTO", {"OTOMATIS", "АВТО", "AUTO"}},
            {"FORCE HIGH", {"TINGGI", "ВЫСОКАЯ", "FORZAR ALTA"}},
            {"NEXT GEN", {"MODERN", "СОВРЕМЕННОЕ", "MODERNA"}},
            {"LAST GEN", {"KLASIK", "КЛАССИЧЕСКОЕ", "CLÁSICA"}},
            {"PERF", {"PERFORMA", "НАГРУЗКА", "RENDIMIENTO"}},
            {"Audio set to %d ms.", {"Latensi audio diatur ke %d ms.", "Задержка звука: %d мс.", "Retardo de audio ajustado a %d ms."}},
            {"Calibrate, or set Video and Audio so the note and the click land together.", {"Kalibrasikan audio dan video agar not muncul tepat saat klik terdengar.", "Выполните калибровку или настройте задержку изображения и звука так, чтобы нота совпадала со щелчком.", "Calibre el retardo o ajuste el vídeo y el audio hasta que la nota y el clic coincidan."}},
            {"How late your TV shows the picture.", {"Jeda sebelum gambar muncul di layar.", "Задержка вывода изображения на экран.", "Retardo de la imagen en la pantalla."}},
            {"How late your TV or speakers play the sound.", {"Jeda sebelum suara terdengar.", "Задержка воспроизведения звука.", "Retardo del sonido en el televisor o los altavoces."}},
            {"Strum up or down to change the offset.", {"Petik ke atas atau ke bawah untuk menyesuaikan latensi.", "Перемещайте клавишу боя вверх или вниз, чтобы изменить задержку.", "Rasguee hacia arriba o hacia abajo para ajustar el retardo."}},
            {"BACK", {"KEMBALI", "НАЗАД", "VOLVER"}},
            {"REMAP", {"ATUR", "ИЗМЕНИТЬ", "ASIGNAR"}},
            {"CANCEL", {"BATAL", "ОТМЕНА", "CANCELAR"}},
            {"HOLD", {"TAHAN", "УДЕРЖИВАЙТЕ", "MANTENGA PULSADO"}},
            {"GREEN", {"HIJAU", "ЗЕЛЁНАЯ", "VERDE"}},
            {"RED", {"MERAH", "КРАСНАЯ", "ROJO"}},
            {"YELLOW", {"KUNING", "ЖЁЛТАЯ", "AMARILLO"}},
            {"BLUE", {"BIRU", "СИНЯЯ", "AZUL"}},
            {"ORANGE", {"ORANYE", "ОРАНЖЕВАЯ", "NARANJA"}},
            {"STRUM UP", {"PETIK ATAS", "БОЙ ВВЕРХ", "RASGUEO ARRIBA"}},
            {"STRUM DOWN", {"PETIK BAWAH", "БОЙ ВНИЗ", "RASGUEO ABAJO"}},
            {"TILT", {"MIRINGKAN", "НАКЛОН", "INCLINAR"}},
            {"RESET TO DEFAULT", {"PULIHKAN SETELAN", "СБРОСИТЬ НАСТРОЙКИ", "RESTABLECER"}},
            {"MODE", {"MODE", "РЕЖИМ", "MODO"}},
            {"KEYBOARD", {"KEYBOARD", "КЛАВИАТУРА", "TECLADO"}},
            {"PAD", {"PAD", "ГЕЙМПАД", "MANDO"}},
            {"PRESS", {"TEKAN", "НАЖМИТЕ", "PULSE"}},
            {"NOT SET", {"BELUM DIATUR", "НЕ НАЗНАЧЕНО", "SIN ASIGNAR"}},
            {"WHAMMY", {"WHAMMY", "РЫЧАГ", "VIBRATO"}},
            {"FOLDER", {"FOLDER", "ПАПКА", "CARPETA"}},
            {"GENRE", {"GENRE", "ЖАНР", "GÉNERO"}},
            {"AUDIO", {"AUDIO", "ЗВУК", "AUDIO"}},
            {"VIDEO", {"VIDEO", "ВИДЕО", "VÍDEO"}},
            {"GAME", {"GAME", "ИГРА", "JUEGO"}},
            {"Audio: %d ms", {"Audio: %d ms", "Звук: %d мс", "Audio: %d ms"}},
            {"Video: %d ms", {"Video: %d ms", "Видео: %d мс", "Vídeo: %d ms"}},
            {"FULL COMBO", {"FULL COMBO", "ПОЛНАЯ СЕРИЯ", "RACHA PERFECTA"}},
            {"E/M SPEED", {"E/M SPEED", "ТЕМП Л/С", "VEL. F/M"}},
            {"H/X SPEED", {"H/X SPEED", "ТЕМП СЛ/Э", "VEL. D/E"}},
        };
        const auto found = labels.find(original);
        if (found == labels.end())
            return std::string(original);
        const auto &caption = found->second;
        if (current == Language::Indonesian)
            return caption.id;
        return guest(russian() ? caption.ru : caption.es);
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
