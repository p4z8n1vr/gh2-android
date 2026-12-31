#include "render/localized_font.h"

#include "cyrillic_font.h"
#include "milo/objects.h"
#include "ui/hindi.h"
#include "ui/language.h"

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace gh2::localized_font
{
    namespace
    {
        // The 64 consecutive Windows-1251 letters plus the two forms of Yo.
        constexpr std::u32string_view kLetters =
            U"АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяЁё";
        constexpr int kRows = 7, kSide = 80;
        constexpr int kPadding = 2;

        struct Atlas
        {
            std::shared_ptr<TextureData> texture = std::make_shared<TextureData>();
            float widths[kLetters.size()]{};

            Atlas()
            {
                stbtt_fontinfo face{};
                if (!stbtt_InitFont(&face, kCyrillicFont, 0))
                    return;
                texture->width = kColumns * kSide;
                texture->height = kRows * kSide;
                texture->text = true;
                texture->rgba.resize(texture->width * texture->height * 4u, 255u);
                for (size_t i = 3; i < texture->rgba.size(); i += 4)
                    texture->rgba[i] = 0;
                int reference = 0;
                stbtt_GetCodepointHMetrics(&face, U'Н', &reference, nullptr);
                // Leave space for the marks on Ё and Й above the capitals.
                const float scale = stbtt_ScaleForMappingEmToPixels(&face, 66.0f);
                for (size_t i = 0; i < kLetters.size(); ++i)
                {
                    const int letter = kLetters[i];
                    int advance = 0, left, top, right, bottom;
                    stbtt_GetCodepointHMetrics(&face, letter, &advance, nullptr);
                    widths[i] = float(advance) / reference;
                    // Store every letter in one tile. Its quad restores the
                    // aspect ratio using the advance of this particular face.
                    const float sx = float(kSide - 2 * kPadding) / advance;
                    stbtt_GetCodepointBitmapBox(&face, letter, sx, scale, &left, &top, &right, &bottom);
                    const int w = right - left, h = bottom - top;
                    if (w <= 0 || h <= 0)
                        continue;
                    std::vector<uint8_t> mask(w * h);
                    stbtt_MakeCodepointBitmap(&face, mask.data(), w, h, w, sx, scale, letter);
                    for (int y = 0; y < h; ++y)
                        for (int x = 0; x < w; ++x)
                        {
                            const int px = x + left + kPadding, py = y + top + 64;
                            if (px < 0 || py < 0 || px >= kSide || py >= kSide)
                                continue;
                            const size_t pos = (i / kColumns * kSide + py) * texture->width + i % kColumns * kSide + px;
                            texture->rgba[pos * 4 + 3] = mask[y * w + x];
                        }
                }
            }
        };

        const Atlas &atlas()
        {
            static const Atlas data;
            return data;
        }

        bool marked(const Vertex &v)
        {
            return v.uv[0] >= kOrigin && v.uv[0] < kOrigin + kColumns &&
                   v.uv[1] >= kOrigin && v.uv[1] < kOrigin + kRows;
        }
    }

    bool extendFont(milo::Bytes &body, uint32_t version)
    {
        const auto font = milo::readFont(body, version);
        if (!font || !font->infoAt)
            return false;
        const auto advance = [&](int code) {
            float value;
            std::memcpy(&value, body.data() + font->infoAt + code * 16 + 12, sizeof(value));
            return value;
        };
        const float width = advance('H');
        if (!(width > 0) || (language::russian() && !atlas().texture->width))
            return false;
        const bool capitals = advance('a') <= 0;
        std::string added;
        const size_t count = language::hindi() ? std::size(devanagari::kCodes) : kLetters.size();
        for (size_t i = 0; i < count; ++i)
        {
            const uint8_t code = language::hindi() ? devanagari::kCodes[i] : language::russianByte(kLetters[i]);
            const size_t tile = capitals && i >= 32 && i < 64 ? i - 32 : capitals && i == 65 ? 64 : i;
            const float w = width * (language::hindi() ? devanagari::advance(i) : atlas().widths[tile]);
            // GetTexCoords adds the cell dimensions to these integral
            // origins. No normal glyph has a UV outside the original sheet.
            const float info[] = {kOrigin + float(tile % kColumns), kOrigin + float(tile / kColumns), w, w};
            std::memcpy(body.data() + font->infoAt + code * 16u, info, sizeof(info));
            if (font->chars.find(char(code)) == std::string::npos)
                added.push_back(char(code));
        }
        const uint32_t size = uint32_t(font->chars.size() + added.size());
        std::memcpy(body.data() + font->charsAt, &size, sizeof(size));
        body.insert(body.begin() + font->charsAt + 4 + font->chars.size(), added.begin(), added.end());
        return true;
    }

    bool draw(const DrawCall &call, std::vector<DrawCall> &draws)
    {
        if (!call.material.texture || !call.material.texture->text || !call.mesh ||
            std::none_of(call.mesh->verts.begin(), call.mesh->verts.end(), marked))
            return false;
        // Text can mix scripts, punctuation and numbers. Keep the original
        // material (including vector glyphs) for the other triangles.
        auto letters = std::make_shared<MeshData>();
        letters->transient = true;
        const auto &indices = call.mesh->indices;
        if (indices.size() % 3 != 0)
            return false;
        letters->indices.reserve(indices.size());
        std::vector<uint16_t> other;
        for (size_t i = 0; i < indices.size(); i += 3)
        {
            const auto first = indices.begin() + i;
            if (*std::max_element(first, first + 3) >= call.mesh->verts.size())
                return false;
            auto &out = marked(call.mesh->verts[*first]) ? letters->indices : other;
            out.insert(out.end(), first, first + 3);
        }
        if (letters->indices.empty())
            return false;
        if (!other.empty())
        {
            auto original = std::make_shared<MeshData>();
            original->transient = true;
            original->verts = call.mesh->verts;
            original->indices = std::move(other);
            draws.push_back(call);
            draws.back().mesh = std::move(original);
        }
        letters->verts = call.mesh->verts;
        draws.push_back(call);
        auto &result = draws.back();
        result.mesh = letters;
        result.material.vectorTable = -1;
        if (language::hindi())
        {
            devanagari::mapWords(*letters, result.material);
            if (letters->indices.empty())
                draws.pop_back();
            return true;
        }
        for (auto &vertex : letters->verts)
        {
            if (!marked(vertex))
                continue;
            for (int axis = 0; axis < 2; ++axis)
            {
                const float at = vertex.uv[axis] - kOrigin;
                const float tile = std::floor(at);
                const float edge = at > tile ? 1.0f : 0.0f;
                vertex.uv[axis] = (tile + edge) / (axis ? kRows : kColumns);
            }
        }
        result.material.texture = atlas().texture;
        return true;
    }
}
