#include "ui/language.h"

#include "ui/hindi.h"

#include <unordered_map>

namespace gh2::language
{
    // RndFont indexes 256 glyphs by byte. Spanish text fits Latin-1,
    // while Russian uses the Cyrillic subset of Windows-1251.
    std::string guest(std::string_view utf8)
    {
        if (hindi())
            return devanagari::encode(utf8);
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
        struct Caption { const char *id, *ru, *es, *hi; };
        static const std::unordered_map<std::string_view, Caption> labels = {
            {"PLAY SHOW", {"MULAI KONSER", "НАЧАТЬ КОНЦЕРТ", "INICIAR CONCIERTO", "कॉन्सर्ट शुरू करें"}},
            {"CHARACTER", {"KARAKTER", "ПЕРСОНАЖ", "PERSONAJE", "कलाकार"}},
            {"GUITAR", {"GITAR", "ГИТАРА", "GUITARRA", "गिटार"}},
            {"VENUE", {"PANGGUNG", "СЦЕНА", "ESCENARIO", "मंच"}},
            {"MODIFIERS", {"MODIFIKASI", "МОДИФИКАТОРЫ", "MODIFICADORES", "विशेष विकल्प"}},
            {"SONG DEFAULTS: ", {"BAWAAN LAGU: ", "НАСТРОЙКИ ПЕСНИ: ", "REPARTO ORIGINAL: ", "मूल चयन: "}},
            {"RANDOM SONG", {"LAGU ACAK", "СЛУЧАЙНАЯ ПЕСНЯ", "CANCIÓN AL AZAR", "कोई भी गीत"}},
            {"HIGH SCORES", {"SKOR TERBAIK", "РЕКОРДЫ", "RÉCORDS", "सर्वश्रेष्ठ स्कोर"}},
            {"SPEED: ", {"TEMPO: ", "ТЕМП: ", "VELOCIDAD: ", "गति: "}},
            {"SPEED", {"TEMPO", "ТЕМП", "VELOCIDAD", "गति"}},
            {"INSTRUMENT: ", {"INSTRUMEN: ", "ИНСТРУМЕНТ: ", "INSTRUMENTO: ", "वाद्ययंत्र: "}},
            {"BASS", {"BAS", "БАС", "BAJO", "बेस"}},
            {"ARTIST", {"ARTIS", "ИСПОЛНИТЕЛЬ", "ARTISTA", "कलाकार"}},
            {"TITLE", {"JUDUL", "НАЗВАНИЕ", "TÍTULO", "शीर्षक"}},
            {"UNKNOWN ARTIST", {"ARTIS TIDAK DIKETAHUI", "НЕИЗВЕСТНЫЙ ИСПОЛНИТЕЛЬ", "ARTISTA DESCONOCIDO", "अज्ञात कलाकार"}},
            {"UNKNOWN CHARTER", {"PEMBUAT CHART TIDAK DIKETAHUI", "АВТОР ПАРТИИ НЕИЗВЕСТЕН", "AUTOR DESCONOCIDO", "चार्ट निर्माता अज्ञात"}},
            {"UNKNOWN GENRE", {"GENRE TIDAK DIKETAHUI", "ЖАНР НЕ УКАЗАН", "GÉNERO SIN ESPECIFICAR", "शैली उपलब्ध नहीं"}},
            {"NO DIFFICULTY", {"LEVEL TIDAK TERSEDIA", "СЛОЖНОСТЬ НЕ УКАЗАНА", "SIN DIFICULTAD", "कठिनाई उपलब्ध नहीं"}},
            {"CHARTER", {"PEMBUAT CHART", "АВТОР ПАРТИИ", "AUTOR DE LA PARTITURA", "चार्ट निर्माता"}},
            {"DIFFICULTY", {"LEVEL", "СЛОЖНОСТЬ", "DIFICULTAD", "कठिनाई"}},
            {"LENGTH", {"DURASI", "ДЛИТЕЛЬНОСТЬ", "DURACIÓN", "अवधि"}},
            {"FAILED", {"GAGAL", "НЕУДАЧА", "SIN COMPLETAR", "अधूरा"}},
            {"  FAILED", {"  GAGAL", "  НЕУДАЧА", "  SIN COMPLETAR", "  अधूरा"}},
            {"ON", {"AKTIF", "ВКЛ.", "SÍ", "चालू"}},
            {"OFF", {"NONAKTIF", "ВЫКЛ.", "NO", "बंद"}},
            {"Game Settings", {"Setelan Game", "Настройки игры", "Ajustes del juego", "खेल की सेटिंग"}},
            {"Controllers", {"Kontroler", "Контроллеры", "Mandos", "कंट्रोलर"}},
            {"Settings", {"Setelan", "Настройки", "Ajustes", "सेटिंग"}},
            {"GAME SETTINGS", {"SETELAN GAME", "НАСТРОЙКИ ИГРЫ", "AJUSTES DEL JUEGO", "खेल की सेटिंग"}},
            {"SETTINGS", {"SETELAN", "НАСТРОЙКИ", "AJUSTES", "सेटिंग"}},
            {"CONTROLLERS", {"KONTROLER", "КОНТРОЛЛЕРЫ", "MANDOS", "कंट्रोलर"}},
            {"CALIBRATE LAG", {"KALIBRASI LATENSI", "КАЛИБРОВКА", "CALIBRAR RETARDO", "विलंब समायोजन"}},
            {"LEFTY FLIP", {"MODE KIDAL", "ДЛЯ ЛЕВШЕЙ", "MODO ZURDO", "बाएँ हाथ का मोड"}},
            {"PHOTO", {"FOTO", "ФОТО", "FOTO", "फ़ोटो"}},
            {"PRACTICE", {"LATIHAN", "ТРЕНИРОВКА", "PRÁCTICA", "अभ्यास"}},
            {"STATS", {"STATISTIK", "СТАТИСТИКА", "ESTADÍSTICAS", "आँकड़े"}},
            {"Speed", {"Tempo", "Темп", "Velocidad", "गति"}},
            {"Best Hit", {"Terbaik", "Рекорд", "Mejor marca", "सर्वश्रेष्ठ"}},
            {"Hit Percent", {"Akurasi", "Точность", "Precisión", "सटीकता"}},
            {"Hit Notes", {"Not tepat", "Сыграно нот", "Notas acertadas", "सही सुर"}},
            {"RETURN", {"KEMBALI", "НАЗАД", "VOLVER", "वापस जाएँ"}},
            {"NOTE SPEED", {"LAJU NOT", "СКОРОСТЬ НОТ", "VELOCIDAD DE NOTAS", "सुरों की गति"}},
            {"HWY LENGTH", {"JARAK NOT", "ДЛИНА ГРИФА", "LONGITUD DEL MÁSTIL", "फ़्रेटबोर्ड की लंबाई"}},
            {"UNLOCK ALL OFF", {"BUKA SEMUA: NONAKTIF", "ОТКРЫТЬ ВСЁ: ВЫКЛ.", "DESBLOQUEAR TODO: NO", "सब खोलें: बंद"}},
            {"UNLOCK ALL ON", {"BUKA SEMUA: AKTIF", "ОТКРЫТЬ ВСЁ: ВКЛ.", "DESBLOQUEAR TODO: SÍ", "सब खोलें: चालू"}},
            {"METRONOME", {"METRONOM", "МЕТРОНОМ", "METRÓNOMO", "मेट्रोनोम"}},
            {"NOTE CLICK", {"KLIK NOT", "ЗВУК НОТ", "SONIDO DE NOTAS", "सुर की ध्वनि"}},
            {"MISS MUTE", {"BISUKAN SAAT MELESET", "ГЛУШИТЬ ПРИ ОШИБКЕ", "SILENCIAR AL FALLAR", "चूक पर ध्वनि बंद"}},
            {"SOLO STEMS", {"SOLO INSTRUMEN", "ТОЛЬКО СВОЯ ПАРТИЯ", "SOLO MI PISTA", "केवल अपनी धुन"}},
            {"FULL", {"LENGKAP", "ПОДРОБНО", "COMPLETO", "विस्तृत"}},
            {"GRAPH", {"GRAFIK", "ГРАФИК", "GRÁFICO", "ग्राफ़"}},
            {"HD FONTS", {"HURUF HD", "ШРИФТЫ HD", "FUENTES HD", "HD फ़ॉन्ट"}},
            {"LIGHTING", {"PENCAHAYAAN", "ОСВЕЩЕНИЕ", "ILUMINACIÓN", "प्रकाश"}},
            {"SCALE", {"SKALA", "МАСШТАБ", "ESCALA", "स्केल"}},
            {"WIDESCREEN", {"LAYAR LEBAR", "ШИРОКИЙ ЭКРАН", "PANTALLA PANORÁMICA", "वाइडस्क्रीन"}},
            {"AUTO", {"OTOMATIS", "АВТО", "AUTO", "स्वतः"}},
            {"FORCE HIGH", {"TINGGI", "ВЫСОКАЯ", "FORZAR ALTA", "हमेशा उच्च"}},
            {"NEXT GEN", {"MODERN", "СОВРЕМЕННОЕ", "MODERNA", "आधुनिक"}},
            {"LAST GEN", {"KLASIK", "КЛАССИЧЕСКОЕ", "CLÁSICA", "पारंपरिक"}},
            {"PERF", {"PERFORMA", "НАГРУЗКА", "RENDIMIENTO", "प्रदर्शन"}},
            {"Audio set to %d ms.", {"Latensi audio diatur ke %d ms.", "Задержка звука: %d мс.", "Retardo de audio ajustado a %d ms.", "ऑडियो विलंब %d मिलीसेकंड पर सेट किया गया।"}},
            {"Calibrate, or set Video and Audio so the note and the click land together.", {"Kalibrasikan audio dan video agar not muncul tepat saat klik terdengar.", "Выполните калибровку или настройте задержку изображения и звука так, чтобы нота совпадала со щелчком.", "Calibre el retardo o ajuste el vídeo y el audio hasta que la nota y el clic coincidan.", "कैलिब्रेशन करें या वीडियो और ऑडियो का विलंब इस तरह समायोजित करें कि सुर और क्लिक एक साथ आएँ।"}},
            {"How late your TV shows the picture.", {"Jeda sebelum gambar muncul di layar.", "Задержка вывода изображения на экран.", "Retardo de la imagen en la pantalla.", "स्क्रीन पर चित्र दिखने में लगने वाला समय।"}},
            {"How late your TV or speakers play the sound.", {"Jeda sebelum suara terdengar.", "Задержка воспроизведения звука.", "Retardo del sonido en el televisor o los altavoces.", "टीवी या स्पीकर से ध्वनि सुनाई देने में लगने वाला समय।"}},
            {"Strum up or down to change the offset.", {"Petik ke atas atau ke bawah untuk menyesuaikan latensi.", "Перемещайте клавишу боя вверх или вниз, чтобы изменить задержку.", "Rasguee hacia arriba o hacia abajo para ajustar el retardo.", "विलंब बदलने के लिए ऊपर या नीचे की ओर स्ट्रम करें।"}},
            {"BACK", {"KEMBALI", "НАЗАД", "VOLVER", "वापस"}},
            {"REMAP", {"ATUR", "ИЗМЕНИТЬ", "ASIGNAR", "बदलें"}},
            {"CANCEL", {"BATAL", "ОТМЕНА", "CANCELAR", "रद्द करें"}},
            {"HOLD", {"TAHAN", "УДЕРЖИВАЙТЕ", "MANTENGA PULSADO", "दबाए रखें"}},
            {"GREEN", {"HIJAU", "ЗЕЛЁНАЯ", "VERDE", "हरा"}},
            {"RED", {"MERAH", "КРАСНАЯ", "ROJO", "लाल"}},
            {"YELLOW", {"KUNING", "ЖЁЛТАЯ", "AMARILLO", "पीला"}},
            {"BLUE", {"BIRU", "СИНЯЯ", "AZUL", "नीला"}},
            {"ORANGE", {"ORANYE", "ОРАНЖЕВАЯ", "NARANJA", "नारंगी"}},
            {"STRUM UP", {"PETIK ATAS", "БОЙ ВВЕРХ", "RASGUEO ARRIBA", "ऊपर स्ट्रम"}},
            {"STRUM DOWN", {"PETIK BAWAH", "БОЙ ВНИЗ", "RASGUEO ABAJO", "नीचे स्ट्रम"}},
            {"TILT", {"MIRINGKAN", "НАКЛОН", "INCLINAR", "झुकाएँ"}},
            {"RESET TO DEFAULT", {"PULIHKAN SETELAN", "СБРОСИТЬ НАСТРОЙКИ", "RESTABLECER", "डिफ़ॉल्ट बहाल करें"}},
            {"MODE", {"MODE", "РЕЖИМ", "MODO", "मोड"}},
            {"KEYBOARD", {"KEYBOARD", "КЛАВИАТУРА", "TECLADO", "कीबोर्ड"}},
            {"PAD", {"PAD", "ГЕЙМПАД", "MANDO", "गेमपैड"}},
            {"PRESS", {"TEKAN", "НАЖМИТЕ", "PULSE", "दबाएँ"}},
            {"NOT SET", {"BELUM DIATUR", "НЕ НАЗНАЧЕНО", "SIN ASIGNAR", "तय नहीं"}},
            {"WHAMMY", {"WHAMMY", "РЫЧАГ", "VIBRATO", "व्हैमी बार"}},
            {"FOLDER", {"FOLDER", "ПАПКА", "CARPETA", "फ़ोल्डर"}},
            {"GENRE", {"GENRE", "ЖАНР", "GÉNERO", "शैली"}},
            {"AUDIO", {"AUDIO", "ЗВУК", "AUDIO", "ऑडियो"}},
            {"VIDEO", {"VIDEO", "ВИДЕО", "VÍDEO", "वीडियो"}},
            {"GAME", {"GAME", "ИГРА", "JUEGO", "खेल"}},
            {"Audio: %d ms", {"Audio: %d ms", "Звук: %d мс", "Audio: %d ms", "ऑडियो: %d मि.से."}},
            {"Video: %d ms", {"Video: %d ms", "Видео: %d мс", "Vídeo: %d ms", "वीडियो: %d मि.से."}},
            {"FULL COMBO", {"FULL COMBO", "ПОЛНАЯ СЕРИЯ", "RACHA PERFECTA", "सभी सुर सही"}},
            {"E/M SPEED", {"E/M SPEED", "ТЕМП Л/С", "VEL. F/M", "गति: सरल और मध्यम"}},
            {"H/X SPEED", {"H/X SPEED", "ТЕМП СЛ/Э", "VEL. D/E", "गति: कठिन और विशेषज्ञ"}},
        };
        const auto found = labels.find(original);
        if (found == labels.end())
            return std::string(original);
        const auto &caption = found->second;
        if (current == Language::Indonesian)
            return caption.id;
        return guest(hindi() ? caption.hi : russian() ? caption.ru : caption.es);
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
