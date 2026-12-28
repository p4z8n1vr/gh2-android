#include "milo/scene.h"

#include "disc/ark.h"

#include <algorithm>
#include <cstring>

namespace gh2::scene
{
    namespace
    {
        using milo::putStr;
        using milo::putU32;
        using milo::str;
        using milo::u32;
    }

    float f32(const Bytes &b, size_t o)
    {
        float v = 0.0f;
        if (o + 4u <= b.size())
            std::memcpy(&v, b.data() + o, 4u);
        return v;
    }

    void putF32(Bytes &out, float v)
    {
        uint32_t u = 0u;
        std::memcpy(&u, &v, 4u);
        putU32(out, u);
    }

    Xfm xfm(const Bytes &b, size_t o)
    {
        Xfm x;
        std::memcpy(x.m, b.data() + o, 36u);
        std::memcpy(x.v, b.data() + o + 36u, 12u);
        return x;
    }

    Bytes bytes(const Xfm &x)
    {
        Bytes out(48u);
        std::memcpy(out.data(), x.m, 36u);
        std::memcpy(out.data() + 36u, x.v, 12u);
        return out;
    }

    Xfm operator*(const Xfm &a, const Xfm &b)
    {
        Xfm r{};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k)
                    r.m[i * 3 + j] += a.m[i * 3 + k] * b.m[k * 3 + j];
        for (int j = 0; j < 3; ++j)
        {
            r.v[j] = b.v[j];
            for (int k = 0; k < 3; ++k)
                r.v[j] += a.v[k] * b.m[k * 3 + j];
        }
        return r;
    }

    Xfm inverse(const Xfm &a)
    {
        const float *m = a.m;
        const float det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) +
                          m[2] * (m[3] * m[7] - m[4] * m[6]);
        const float d = det != 0.0f ? 1.0f / det : 0.0f;
        Xfm r{{(m[4] * m[8] - m[5] * m[7]) * d, (m[2] * m[7] - m[1] * m[8]) * d, (m[1] * m[5] - m[2] * m[4]) * d,
               (m[5] * m[6] - m[3] * m[8]) * d, (m[0] * m[8] - m[2] * m[6]) * d, (m[2] * m[3] - m[0] * m[5]) * d,
               (m[3] * m[7] - m[4] * m[6]) * d, (m[1] * m[6] - m[0] * m[7]) * d, (m[0] * m[4] - m[1] * m[3]) * d},
              {}};
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                r.v[j] -= a.v[k] * r.m[k * 3 + j];
        return r;
    }

    size_t transEnd(const Bytes &b, size_t o)
    {
        o += 104u;
        str(b, o);
        o += 1u;
        str(b, o);
        return o;
    }

    Bytes renamed(const Bytes &b, const std::string &from, const std::string &to)
    {
        Bytes key;
        putStr(key, from);
        const auto at = std::search(b.begin(), b.end(), key.begin(), key.end());
        if (at == b.end())
            return b;
        Bytes out(b.begin(), at);
        putStr(out, to);
        out.insert(out.end(), at + static_cast<std::ptrdiff_t>(key.size()), b.end());
        return out;
    }

    std::optional<size_t> arrayEnd(const Bytes &b, size_t o)
    {
        if (o + 6u > b.size())
            return std::nullopt;
        const uint32_t size = b[o] | (b[o + 1u] << 8);
        o += 6u;
        for (uint32_t i = 0; i < size; ++i)
        {
            const uint32_t type = u32(b, o);
            o += 4u;
            if (type == 0x10u || type == 0x11u || type == 0x13u)
            {
                const auto end = arrayEnd(b, o);
                if (!end)
                    return std::nullopt;
                o = *end;
            }
            else if (type == 0u || type == 1u)
                o += 4u;
            else if (type == 4u || type == 5u || type == 0x12u)
                str(b, o);
            else
                return std::nullopt;
            if (o > b.size())
                return std::nullopt;
        }
        return o;
    }

    std::optional<size_t> headerEnd(const Bytes &b, size_t o)
    {
        o += 4u;
        str(b, o);
        if (o >= b.size())
            return std::nullopt;
        return b[o] != 0u ? arrayEnd(b, o + 1u) : std::optional<size_t>(o + 1u);
    }

    std::optional<milo::Dir> loadScene(size_t disc, const std::string &path)
    {
        const auto file = ark::readFile(disc, path);
        return file ? milo::read(*file) : std::nullopt;
    }

    Bytes texWith(const Bytes &tex, const Bytes &bitmap, bool sized)
    {
        // GH2's Tex 10 has two more words and a byte before the size.
        const size_t at = u32(tex, 0u) >= 10u ? 13u : 4u;
        size_t head = at + 12u;
        str(tex, head);
        head += 9u;
        if (tex.size() < head || bitmap.size() < 32u)
            return {};
        Bytes out(tex.begin(), tex.begin() + static_cast<std::ptrdiff_t>(head));
        if (sized)
        {
            const uint32_t size[3] = {static_cast<uint32_t>(bitmap[7] | bitmap[8] << 8),
                                      static_cast<uint32_t>(bitmap[9] | bitmap[10] << 8), bitmap[1]};
            std::memcpy(out.data() + at, size, sizeof size);
        }
        out.back() = 0u;
        out.insert(out.end(), bitmap.begin(), bitmap.end());
        return out;
    }
}
