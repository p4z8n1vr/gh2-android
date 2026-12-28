#pragma once

#include "milo/milo.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gh2::scene
{
    using milo::Bytes;

    float f32(const Bytes &b, size_t o);
    void putF32(Bytes &out, float v);

    // A transform as stored: three axis rows, then the position. Points
    // are rows: world = local * parent, as GH2's own bones check out.
    struct Xfm
    {
        float m[9];
        float v[3];
    };

    Xfm xfm(const Bytes &b, size_t o);
    Bytes bytes(const Xfm &x);
    Xfm operator*(const Xfm &a, const Xfm &b);
    Xfm inverse(const Xfm &a);

    size_t transEnd(const Bytes &b, size_t o);
    Bytes renamed(const Bytes &b, const std::string &from, const std::string &to);

    // The end of a DataArray at `o` (DataArray::Load, 0x2b0d88: a u16
    // size, line and id, then its nodes), or none for a node not known.
    std::optional<size_t> arrayEnd(const Bytes &b, size_t o);

    // Where Hmx::Object's header at `o` ends (0x2c2018): a revision, the
    // type, and TypeProps::Load's flag and array.
    std::optional<size_t> headerEnd(const Bytes &b, size_t o);

    std::optional<milo::Dir> loadScene(size_t disc, const std::string &path);

    Bytes texWith(const Bytes &tex, const Bytes &bitmap, bool sized);
}
