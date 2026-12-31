#include "ui/hindi.h"

#include "render/localized_font.h"

#include <miniz.h>

#include <algorithm>
#include <iterator>

namespace gh2::devanagari
{
    namespace
    {
        struct Word
        {
            std::string_view text;
            int x, y, width;
        };

#include "hindi_font.h"

        const std::shared_ptr<TextureData> &atlas()
        {
            static const auto texture = [] {
                auto result = std::make_shared<TextureData>();
                std::vector<uint8_t> alpha(kWidth * kHeight);
                if (tinfl_decompress_mem_to_mem(alpha.data(), alpha.size(), kMask, sizeof(kMask),
                                                TINFL_FLAG_PARSE_ZLIB_HEADER) != alpha.size())
                    return result;
                result->text = true;
                result->width = kWidth;
                result->height = kHeight;
                result->rgba.resize(alpha.size() * 4, 255u);
                for (size_t i = 0; i < alpha.size(); ++i)
                    result->rgba[4 * i + 3] = alpha[i];
                return result;
            }();
            return texture;
        }

        // A Devanagari code point (U+0900..U+097F) always spans three UTF-8 bytes.
        bool letter(std::string_view text, size_t at)
        {
            return at + 2 < text.size() && text[at] == '\xe0' &&
                   (text[at + 1] == '\xa4' || text[at + 1] == '\xa5');
        }

        int symbol(const Vertex &v)
        {
            return int(v.uv[1] - localized_font::kOrigin) * localized_font::kColumns +
                   int(v.uv[0] - localized_font::kOrigin);
        }
    }

    std::string encode(std::string_view utf8)
    {
        std::string bytes;
        for (size_t i = 0; i < utf8.size();)
        {
            if (!letter(utf8, i))
            {
                bytes.push_back(utf8[i++]);
                continue;
            }
            const size_t start = i;
            do
                i += 3;
            while (letter(utf8, i));
            const auto text = utf8.substr(start, i - start);
            const auto word = std::lower_bound(std::begin(kWords), std::end(kWords), text,
                                               [](const Word &w, auto key) { return w.text < key; });
            if (word == std::end(kWords) || word->text != text)
            {
                bytes.push_back('?');
                continue;
            }
            // Three digits identify a shaped word. Extra advances let the guest
            // measure and wrap the word at its actual width, in fifths of an H.
            const auto id = word - kWords;
            for (int shift : {8, 4, 0})
                bytes.push_back(static_cast<char>(kCodes[(id >> shift) & 15]));
            int extra = (word->width * 5 + kCell / 4) / (kCell / 2) - 3;
            while (extra > 0)
            {
                const int step = std::min(6, extra);
                bytes.push_back(static_cast<char>(kCodes[15 + step]));
                extra -= step;
            }
        }
        return bytes;
    }

    size_t wordBoundary(std::string_view line, size_t end)
    {
        const auto marker = [](unsigned char c) {
            return std::find(std::begin(kCodes), std::end(kCodes), c) != std::end(kCodes);
        };
        if (end < line.size() && marker(line[end]))
            while (end > 0 && marker(line[end - 1]))
                --end;
        return end;
    }

    void mapWords(MeshData &mesh, Material &material)
    {
        // RndText emits two triangles per symbol, in reading order. Span the
        // outer edges with one quad so conjuncts and vowel marks stay intact.
        const auto &indices = mesh.indices;
        std::vector<uint16_t> words;
        const auto digit = [&](size_t i) { return symbol(mesh.verts[indices[i]]); };
        for (size_t i = 0; i + 18 <= indices.size();)
        {
            const size_t first = i;
            const int id = digit(i) * 256 + digit(i + 6) * 16 + digit(i + 12);
            i += 18;
            while (i + 6 <= indices.size() && digit(i) >= 16)
                i += 6;
            if (id < 0 || static_cast<size_t>(id) >= std::size(kWords))
                continue;
            const auto &word = kWords[id];
            const auto a = indices[first], b = indices[first + 1], c = indices[i - 2], d = indices[i - 1];
            const auto uv = [&](uint16_t vertex, int x, int y) {
                mesh.verts[vertex].uv[0] = float(x) / kWidth;
                mesh.verts[vertex].uv[1] = float(y) / kHeight;
            };
            uv(a, word.x, word.y);
            uv(b, word.x, word.y + kCell);
            uv(c, word.x + word.width, word.y + kCell);
            uv(d, word.x + word.width, word.y);
            words.insert(words.end(), {a, b, c, a, c, d});
        }
        mesh.indices = std::move(words);
        material.texture = atlas();
    }
}
