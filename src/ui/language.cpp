#include "ui/language.h"

#include "ui/hindi.h"

#include <unordered_map>

namespace gh2::language
{
    // RndFont indexes 256 glyphs by byte. French and Spanish use Latin-1,
    // while Russian uses the Cyrillic subset of Windows-1251.
    std::string guest(std::string_view utf8)
    {
        if (hindi())
            return devanagari::encode(utf8);
        if (!russian() && current != Language::Spanish && current != Language::French)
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
        struct Caption { const char *id, *ru, *es, *hi, *fr; };
        static const std::unordered_map<std::string_view, Caption> labels = {
            {"PLAY SHOW", {"MULAI KONSER", "НАЧАТЬ КОНЦЕРТ", "INICIAR CONCIERTO", "कॉन्सर्ट शुरू करें", "LANCER LE CONCERT"}},
            {"CHARACTER", {"KARAKTER", "ПЕРСОНАЖ", "PERSONAJE", "कलाकार", "PERSONNAGE"}},
            {"GUITAR", {"GITAR", "ГИТАРА", "GUITARRA", "गिटार", "GUITARE"}},
            {"VENUE", {"PANGGUNG", "СЦЕНА", "ESCENARIO", "मंच", "SALLE"}},
            {"MODIFIERS", {"MODIFIKASI", "МОДИФИКАТОРЫ", "MODIFICADORES", "विशेष विकल्प", "MODIFICATEURS"}},
            {"SONG DEFAULTS: ", {"BAWAAN LAGU: ", "НАСТРОЙКИ ПЕСНИ: ", "REPARTO ORIGINAL: ", "मूल चयन: ", "PARTIES PAR DÉFAUT : "}},
            {"RANDOM SONG", {"LAGU ACAK", "СЛУЧАЙНАЯ ПЕСНЯ", "CANCIÓN AL AZAR", "कोई भी गीत", "MORCEAU AU HASARD"}},
            {"HIGH SCORES", {"SKOR TERBAIK", "РЕКОРДЫ", "RÉCORDS", "सर्वश्रेष्ठ स्कोर", "RECORDS"}},
            {"SPEED: ", {"TEMPO: ", "ТЕМП: ", "VELOCIDAD: ", "गति: ", "VITESSE : "}},
            {"SPEED", {"TEMPO", "ТЕМП", "VELOCIDAD", "गति", "VITESSE"}},
            {"INSTRUMENT: ", {"INSTRUMEN: ", "ИНСТРУМЕНТ: ", "INSTRUMENTO: ", "वाद्ययंत्र: ", "INSTRUMENT : "}},
            {"BASS", {"BAS", "БАС", "BAJO", "बेस", "BASSE"}},
            {"ARTIST", {"ARTIS", "ИСПОЛНИТЕЛЬ", "ARTISTA", "कलाकार", "ARTISTE"}},
            {"TITLE", {"JUDUL", "НАЗВАНИЕ", "TÍTULO", "शीर्षक", "TITRE"}},
            {"UNKNOWN ARTIST", {"ARTIS TIDAK DIKETAHUI", "НЕИЗВЕСТНЫЙ ИСПОЛНИТЕЛЬ", "ARTISTA DESCONOCIDO", "अज्ञात कलाकार", "ARTISTE INCONNU"}},
            {"UNKNOWN CHARTER", {"PEMBUAT CHART TIDAK DIKETAHUI", "АВТОР ПАРТИИ НЕИЗВЕСТЕН", "AUTOR DESCONOCIDO", "चार्ट निर्माता अज्ञात", "AUTEUR INCONNU"}},
            {"UNKNOWN GENRE", {"GENRE TIDAK DIKETAHUI", "ЖАНР НЕ УКАЗАН", "GÉNERO SIN ESPECIFICAR", "शैली उपलब्ध नहीं", "GENRE INCONNU"}},
            {"NO DIFFICULTY", {"LEVEL TIDAK TERSEDIA", "СЛОЖНОСТЬ НЕ УКАЗАНА", "SIN DIFICULTAD", "कठिनाई उपलब्ध नहीं", "DIFFICULTÉ INCONNUE"}},
            {"CHARTER", {"PEMBUAT CHART", "АВТОР ПАРТИИ", "AUTOR DE LA PARTITURA", "चार्ट निर्माता", "AUTEUR DE LA PARTITION"}},
            {"DIFFICULTY", {"LEVEL", "СЛОЖНОСТЬ", "DIFICULTAD", "कठिनाई", "DIFFICULTÉ"}},
            {"LENGTH", {"DURASI", "ДЛИТЕЛЬНОСТЬ", "DURACIÓN", "अवधि", "DURÉE"}},
            {"FAILED", {"GAGAL", "НЕУДАЧА", "SIN COMPLETAR", "अधूरा", "ÉCHEC"}},
            {"  FAILED", {"  GAGAL", "  НЕУДАЧА", "  SIN COMPLETAR", "  अधूरा", "  ÉCHEC"}},
            {"ON", {"AKTIF", "ВКЛ.", "SÍ", "चालू", "OUI"}},
            {"OFF", {"NONAKTIF", "ВЫКЛ.", "NO", "बंद", "NON"}},
            {"Game Settings", {"Setelan Game", "Настройки игры", "Ajustes del juego", "खेल की सेटिंग", "Paramètres du jeu"}},
            {"Controllers", {"Kontroler", "Контроллеры", "Mandos", "कंट्रोलर", "Manettes"}},
            {"Settings", {"Setelan", "Настройки", "Ajustes", "सेटिंग", "Paramètres"}},
            {"GAME SETTINGS", {"SETELAN GAME", "НАСТРОЙКИ ИГРЫ", "AJUSTES DEL JUEGO", "खेल की सेटिंग", "PARAMÈTRES DU JEU"}},
            {"SETTINGS", {"SETELAN", "НАСТРОЙКИ", "AJUSTES", "सेटिंग", "PARAMÈTRES"}},
            {"CONTROLLERS", {"KONTROLER", "КОНТРОЛЛЕРЫ", "MANDOS", "कंट्रोलर", "MANETTES"}},
            {"CALIBRATE LAG", {"KALIBRASI LATENSI", "КАЛИБРОВКА", "CALIBRAR RETARDO", "विलंब समायोजन", "RÉGLER LA LATENCE"}},
            {"LEFTY FLIP", {"MODE KIDAL", "ДЛЯ ЛЕВШЕЙ", "MODO ZURDO", "बाएँ हाथ का मोड", "MODE GAUCHER"}},
            {"PHOTO", {"FOTO", "ФОТО", "FOTO", "फ़ोटो", "PHOTO"}},
            {"PRACTICE", {"LATIHAN", "ТРЕНИРОВКА", "PRÁCTICA", "अभ्यास", "ENTRAÎNEMENT"}},
            {"STATS", {"STATISTIK", "СТАТИСТИКА", "ESTADÍSTICAS", "आँकड़े", "STATISTIQUES"}},
            {"Speed", {"Tempo", "Темп", "Velocidad", "गति", "Vitesse"}},
            {"Best Hit", {"Terbaik", "Рекорд", "Mejor marca", "सर्वश्रेष्ठ", "Record"}},
            {"Hit Percent", {"Akurasi", "Точность", "Precisión", "सटीकता", "Précision"}},
            {"Hit Notes", {"Not tepat", "Сыграно нот", "Notas acertadas", "सही सुर", "Notes réussies"}},
            {"RETURN", {"KEMBALI", "НАЗАД", "VOLVER", "वापस जाएँ", "RETOUR"}},
            {"NOTE SPEED", {"LAJU NOT", "СКОРОСТЬ НОТ", "VELOCIDAD DE NOTAS", "सुरों की गति", "VITESSE DES NOTES"}},
            {"HWY LENGTH", {"JARAK NOT", "ДЛИНА ГРИФА", "LONGITUD DEL MÁSTIL", "फ़्रेटबोर्ड की लंबाई", "LONGUEUR DU MANCHE"}},
            {"UNLOCK ALL OFF", {"BUKA SEMUA: NONAKTIF", "ОТКРЫТЬ ВСЁ: ВЫКЛ.", "DESBLOQUEAR TODO: NO", "सब खोलें: बंद", "TOUT DÉBLOQUER : NON"}},
            {"UNLOCK ALL ON", {"BUKA SEMUA: AKTIF", "ОТКРЫТЬ ВСЁ: ВКЛ.", "DESBLOQUEAR TODO: SÍ", "सब खोलें: चालू", "TOUT DÉBLOQUER : OUI"}},
            {"METRONOME", {"METRONOM", "МЕТРОНОМ", "METRÓNOMO", "मेट्रोनोम", "MÉTRONOME"}},
            {"NOTE CLICK", {"KLIK NOT", "ЗВУК НОТ", "SONIDO DE NOTAS", "सुर की ध्वनि", "CLIC DES NOTES"}},
            {"MISS MUTE", {"BISUKAN SAAT MELESET", "ГЛУШИТЬ ПРИ ОШИБКЕ", "SILENCIAR AL FALLAR", "चूक पर ध्वनि बंद", "COUPURE EN CAS D'ERREUR"}},
            {"SOLO STEMS", {"SOLO INSTRUMEN", "ТОЛЬКО СВОЯ ПАРТИЯ", "SOLO MI PISTA", "केवल अपनी धुन", "PISTE SOLO"}},
            {"FULL", {"LENGKAP", "ПОДРОБНО", "COMPLETO", "विस्तृत", "DÉTAILLÉ"}},
            {"GRAPH", {"GRAFIK", "ГРАФИК", "GRÁFICO", "ग्राफ़", "GRAPHIQUE"}},
            {"HD FONTS", {"HURUF HD", "ШРИФТЫ HD", "FUENTES HD", "HD फ़ॉन्ट", "POLICES HD"}},
            {"LIGHTING", {"PENCAHAYAAN", "ОСВЕЩЕНИЕ", "ILUMINACIÓN", "प्रकाश", "ÉCLAIRAGE"}},
            {"SCALE", {"SKALA", "МАСШТАБ", "ESCALA", "स्केल", "ÉCHELLE"}},
            {"WIDESCREEN", {"LAYAR LEBAR", "ШИРОКИЙ ЭКРАН", "PANTALLA PANORÁMICA", "वाइडस्क्रीन", "ÉCRAN LARGE"}},
            {"AUTO", {"OTOMATIS", "АВТО", "AUTO", "स्वतः", "AUTO"}},
            {"FORCE HIGH", {"TINGGI", "ВЫСОКАЯ", "FORZAR ALTA", "हमेशा उच्च", "QUALITÉ MAXIMALE"}},
            {"NEXT GEN", {"MODERN", "СОВРЕМЕННОЕ", "MODERNA", "आधुनिक", "MODERNE"}},
            {"LAST GEN", {"KLASIK", "КЛАССИЧЕСКОЕ", "CLÁSICA", "पारंपरिक", "CLASSIQUE"}},
            {"PERF", {"PERFORMA", "НАГРУЗКА", "RENDIMIENTO", "प्रदर्शन", "PERFORMANCES"}},
            {"Audio set to %d ms.", {"Latensi audio diatur ke %d ms.", "Задержка звука: %d мс.", "Retardo de audio ajustado a %d ms.", "ऑडियो विलंब %d मिलीसेकंड पर सेट किया गया।", "Latence audio réglée sur %d ms."}},
            {"Calibrate, or set Video and Audio so the note and the click land together.", {"Kalibrasikan audio dan video agar not muncul tepat saat klik terdengar.", "Выполните калибровку или настройте задержку изображения и звука так, чтобы нота совпадала со щелчком.", "Calibre el retardo o ajuste el vídeo y el audio hasta que la nota y el clic coincidan.", "कैलिब्रेशन करें या वीडियो और ऑडियो का विलंब इस तरह समायोजित करें कि सुर और क्लिक एक साथ आएँ।", "Lancez le calibrage ou réglez les latences vidéo et audio pour synchroniser la note et le clic."}},
            {"How late your TV shows the picture.", {"Jeda sebelum gambar muncul di layar.", "Задержка вывода изображения на экран.", "Retardo de la imagen en la pantalla.", "स्क्रीन पर चित्र दिखने में लगने वाला समय।", "Délai d'affichage de votre téléviseur."}},
            {"How late your TV or speakers play the sound.", {"Jeda sebelum suara terdengar.", "Задержка воспроизведения звука.", "Retardo del sonido en el televisor o los altavoces.", "टीवी या स्पीकर से ध्वनि सुनाई देने में लगने वाला समय।", "Délai de diffusion du son par votre téléviseur ou vos enceintes."}},
            {"Strum up or down to change the offset.", {"Petik ke atas atau ke bawah untuk menyesuaikan latensi.", "Перемещайте клавишу боя вверх или вниз, чтобы изменить задержку.", "Rasguee hacia arriba o hacia abajo para ajustar el retardo.", "विलंब बदलने के लिए ऊपर या नीचे की ओर स्ट्रम करें।", "Grattez vers le haut ou le bas pour ajuster la latence."}},
            {"BACK", {"KEMBALI", "НАЗАД", "VOLVER", "वापस", "RETOUR"}},
            {"REMAP", {"ATUR", "ИЗМЕНИТЬ", "ASIGNAR", "बदलें", "RÉAFFECTER"}},
            {"CANCEL", {"BATAL", "ОТМЕНА", "CANCELAR", "रद्द करें", "ANNULER"}},
            {"HOLD", {"TAHAN", "УДЕРЖИВАЙТЕ", "MANTENGA PULSADO", "दबाए रखें", "MAINTENIR"}},
            {"GREEN", {"HIJAU", "ЗЕЛЁНАЯ", "VERDE", "हरा", "VERT"}},
            {"RED", {"MERAH", "КРАСНАЯ", "ROJO", "लाल", "ROUGE"}},
            {"YELLOW", {"KUNING", "ЖЁЛТАЯ", "AMARILLO", "पीला", "JAUNE"}},
            {"BLUE", {"BIRU", "СИНЯЯ", "AZUL", "नीला", "BLEU"}},
            {"ORANGE", {"ORANYE", "ОРАНЖЕВАЯ", "NARANJA", "नारंगी", "ORANGE"}},
            {"STRUM UP", {"PETIK ATAS", "БОЙ ВВЕРХ", "RASGUEO ARRIBA", "ऊपर स्ट्रम", "MÉDIATOR HAUT"}},
            {"STRUM DOWN", {"PETIK BAWAH", "БОЙ ВНИЗ", "RASGUEO ABAJO", "नीचे स्ट्रम", "MÉDIATOR BAS"}},
            {"TILT", {"MIRINGKAN", "НАКЛОН", "INCLINAR", "झुकाएँ", "INCLINER"}},
            {"RESET TO DEFAULT", {"PULIHKAN SETELAN", "СБРОСИТЬ НАСТРОЙКИ", "RESTABLECER", "डिफ़ॉल्ट बहाल करें", "RÉINITIALISER"}},
            {"MODE", {"MODE", "РЕЖИМ", "MODO", "मोड", "MODE"}},
            {"KEYBOARD", {"KEYBOARD", "КЛАВИАТУРА", "TECLADO", "कीबोर्ड", "CLAVIER"}},
            {"PAD", {"PAD", "ГЕЙМПАД", "MANDO", "गेमपैड", "MANETTE"}},
            {"PRESS", {"TEKAN", "НАЖМИТЕ", "PULSE", "दबाएँ", "APPUYER"}},
            {"NOT SET", {"BELUM DIATUR", "НЕ НАЗНАЧЕНО", "SIN ASIGNAR", "तय नहीं", "NON ATTRIBUÉ"}},
            {"WHAMMY", {"WHAMMY", "РЫЧАГ", "VIBRATO", "व्हैमी बार", "VIBRATO"}},
            {"FOLDER", {"FOLDER", "ПАПКА", "CARPETA", "फ़ोल्डर", "DOSSIER"}},
            {"GENRE", {"GENRE", "ЖАНР", "GÉNERO", "शैली", "GENRE"}},
            {"AUDIO", {"AUDIO", "ЗВУК", "AUDIO", "ऑडियो", "AUDIO"}},
            {"VIDEO", {"VIDEO", "ВИДЕО", "VÍDEO", "वीडियो", "VIDÉO"}},
            {"GAME", {"GAME", "ИГРА", "JUEGO", "खेल", "JEU"}},
            {"Audio: %d ms", {"Audio: %d ms", "Звук: %d мс", "Audio: %d ms", "ऑडियो: %d मि.से.", "Audio : %d ms"}},
            {"Video: %d ms", {"Video: %d ms", "Видео: %d мс", "Vídeo: %d ms", "वीडियो: %d मि.से.", "Vidéo : %d ms"}},
            {"FULL COMBO", {"FULL COMBO", "ПОЛНАЯ СЕРИЯ", "RACHA PERFECTA", "सभी सुर सही", "SANS-FAUTE"}},
            {"E/M SPEED", {"E/M SPEED", "ТЕМП Л/С", "VEL. F/M", "गति: सरल और मध्यम", "VITESSE F/M"}},
            {"H/X SPEED", {"H/X SPEED", "ТЕМП СЛ/Э", "VEL. D/E", "गति: कठिन और विशेषज्ञ", "VITESSE D/E"}},
        };
        const auto found = labels.find(original);
        if (found == labels.end())
            return std::string(original);
        const auto &caption = found->second;
        return guest(text(found->first.data(), caption.id, caption.ru, caption.es, caption.hi, caption.fr));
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
