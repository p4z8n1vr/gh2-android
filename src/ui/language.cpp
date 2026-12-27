#include "ui/language.h"

#include <unordered_map>

namespace gh2::language
{
    std::string_view label(std::string_view original)
    {
        if (!indonesian)
            return original;
        static const std::unordered_map<std::string_view, std::string_view> labels = {
            {"PLAY SHOW", "MULAI KONSER"}, {"CHARACTER", "KARAKTER"}, {"GUITAR", "GITAR"}, {"VENUE", "PANGGUNG"},
            {"MODIFIERS", "MODIFIKASI"}, {"SONG DEFAULTS: ", "BAWAAN LAGU: "}, {"RANDOM SONG", "LAGU ACAK"},
            {"HIGH SCORES", "SKOR TERBAIK"}, {"SPEED: ", "TEMPO: "}, {"SPEED", "TEMPO"},
            {"INSTRUMENT: ", "INSTRUMEN: "}, {"BASS", "BAS"}, {"ARTIST", "ARTIS"}, {"TITLE", "JUDUL"},
            {"CHARTER", "PEMBUAT CHART"}, {"DIFFICULTY", "LEVEL"}, {"LENGTH", "DURASI"},
            {"FAILED", "GAGAL"}, {"  FAILED", "  GAGAL"}, {"ON", "AKTIF"}, {"OFF", "NONAKTIF"},
            {"Game Settings", "Setelan Game"}, {"Controllers", "Kontroler"}, {"Settings", "Setelan"},
            {"GAME SETTINGS", "SETELAN GAME"}, {"SETTINGS", "SETELAN"}, {"CONTROLLERS", "KONTROLER"},
            {"CALIBRATE LAG", "KALIBRASI LATENSI"}, {"LEFTY FLIP", "MODE KIDAL"}, {"PHOTO", "FOTO"},
            {"PRACTICE", "LATIHAN"}, {"STATS", "STATISTIK"}, {"Speed", "Tempo"}, {"Best Hit", "Terbaik"},
            {"Hit Percent", "Akurasi"}, {"Hit Notes", "Not tepat"}, {"RETURN", "KEMBALI"},
            {"NOTE SPEED", "LAJU NOT"}, {"HWY LENGTH", "JARAK NOT"}, {"UNLOCK ALL OFF", "BUKA SEMUA: NONAKTIF"},
            {"UNLOCK ALL ON", "BUKA SEMUA: AKTIF"}, {"METRONOME", "METRONOM"}, {"NOTE CLICK", "KLIK NOT"},
            {"MISS MUTE", "BISUKAN SAAT MELESET"}, {"SOLO STEMS", "SOLO INSTRUMEN"}, {"FULL", "LENGKAP"},
            {"GRAPH", "GRAFIK"}, {"HD FONTS", "HURUF HD"}, {"LIGHTING", "PENCAHAYAAN"}, {"SCALE", "SKALA"},
            {"WIDESCREEN", "LAYAR LEBAR"}, {"AUTO", "OTOMATIS"}, {"FORCE HIGH", "TINGGI"},
            {"NEXT GEN", "MODERN"}, {"LAST GEN", "KLASIK"}, {"PERF", "PERFORMA"},
            {"Audio set to %d ms.", "Latensi audio diatur ke %d ms."},
            {"Calibrate, or set Video and Audio so the note and the click land together.",
             "Kalibrasikan audio dan video agar not muncul tepat saat klik terdengar."},
            {"How late your TV shows the picture.", "Jeda sebelum gambar muncul di layar."},
            {"How late your TV or speakers play the sound.", "Jeda sebelum suara terdengar."},
            {"Strum up or down to change the offset.", "Petik ke atas atau ke bawah untuk menyesuaikan latensi."},
            {"BACK", "KEMBALI"}, {"REMAP", "ATUR"}, {"CANCEL", "BATAL"}, {"HOLD", "TAHAN"},
            {"GREEN", "HIJAU"}, {"RED", "MERAH"}, {"YELLOW", "KUNING"}, {"BLUE", "BIRU"}, {"ORANGE", "ORANYE"},
            {"STRUM UP", "PETIK ATAS"}, {"STRUM DOWN", "PETIK BAWAH"}, {"TILT", "MIRINGKAN"},
            {"RESET TO DEFAULT", "PULIHKAN SETELAN"},
        };
        const auto found = labels.find(original);
        return found == labels.end() ? original : found->second;
    }

    void translateUi(std::string &script)
    {
        if (!indonesian)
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
