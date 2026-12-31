#pragma once

#include <cctype>
#include <string>
#include <string_view>

namespace gh2::language
{
    // Set once by the launcher before the game process starts its worker threads.
    enum class Language { English, Indonesian, Russian, Spanish, Hindi, French };
    inline Language current = Language::English;

    inline void select(std::string_view tag)
    {
        if (tag == "fr")
            current = Language::French;
        else if (tag == "hi")
            current = Language::Hindi;
        else if (tag == "es")
            current = Language::Spanish;
        else if (tag == "ru")
            current = Language::Russian;
        else if (tag == "id")
            current = Language::Indonesian;
        else
            current = Language::English;
    }

    inline bool hindi() { return current == Language::Hindi; }
    inline bool russian() { return current == Language::Russian; }

    // Native dialogs use UTF-8. Only game text needs the guest encoding.
    inline const char *text(const char *english, const char *id, const char *ru, const char *es,
                            const char *hi, const char *fr)
    {
        switch (current)
        {
        case Language::French: return fr;
        case Language::Hindi: return hi;
        case Language::Spanish: return es;
        case Language::Russian: return ru;
        case Language::Indonesian: return id;
        default: return english;
        }
    }

    // Windows-1251 slots shared by the guest string encoder and font loader.
    constexpr unsigned char russianByte(char32_t cp)
    {
        if (cp >= U'А' && cp <= U'я')
            return static_cast<unsigned char>(0xc0 + cp - U'А');
        return cp == U'Ё' ? 0xa8 : cp == U'ё' ? 0xb8 : 0;
    }

    inline char upperRussian(unsigned char c)
    {
        return static_cast<char>(c == 0xb8 ? 0xa8 : c >= 0xe0 ? c - 0x20 : std::toupper(c));
    }

    std::string guest(std::string_view utf8);
    std::string label(std::string_view original);
    void translateUi(std::string &script);
}
