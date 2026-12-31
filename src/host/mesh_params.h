#pragma once

#include "host/mesh_push.h"
#include "milo/layout.h"
#include "render/camera.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gh2
{
    // The menus and HUD also use perspective, in the front 0.02 of the
    // depth range. The highway extends to 0.1 and the venue beyond it.
    // Choose per draw since a texture can also appear in the HUD.
    inline bool useAnisotropy(const DrawCall &draw, const Camera &camera)
    {
        constexpr float hudDepth = 0.02f;
        const Material &m = draw.material;
        return camera.yFov > 0.0f && camera.zRange[1] > hudDepth && !camera.target &&
               !draw.screen && !draw.shadowCaster && !m.renderTarget && !m.spread && m.vectorTable < 0 &&
               m.texture && !m.texture->text && !m.texture->cube && (m.texture->width > 1 || m.texture->height > 1);
    }

    // The lighting program a draw runs. PsMat::Update counts a material
    // lit when it has use_environ or is not prelit (0x19d12c). Select
    // passes the environ's program for use_environ, else 0x7c5 with
    // use_environ clear, which stores the material colour, clamped to 1,
    // to every vert (0x3e58). An unlit material, prelit alone, runs 0x614:
    // the vertex colour as it is.
    inline uint32_t colorMode(const DrawCall &draw)
    {
        if (!draw.material.useEnviron)
            return draw.material.prelit ? kColorVertex : kColorMaterial;
        if (draw.environment.kind == Environ::kPoint)
            return kColorPoint;
        return draw.environment.kind == Environ::kDirectional ? kColorDirectional : kColorAmbient;
    }

    // Ambient (w 1), the three light colours (w 0, unused slots black),
    // then each light's direction taken into the mesh's space through the
    // rows of its lighting matrix, as the directional program does before
    // its loop (0x3788..0x37c8): d = n . direction.
    //
    // A point light fills the same block as the point program reads it
    // (0x21b0..0x2238): its colour in [1], its position taken relative to
    // the mesh's origin (qw679) and into the mesh's space through the rows
    // in [4] with -1/range in w, and range squared in [5] w.
    inline void writeLighting(const DrawCall &draw, Vec4 *out)
    {
        const Environ &e = draw.environment;
        out[0] = {{e.ambient[0], e.ambient[1], e.ambient[2], 1.0f}};
        if (e.kind == Environ::kPoint)
        {
            out[1] = {{e.color[0][0], e.color[0][1], e.color[0][2], 0.0f}};
            out[2] = out[3] = out[6] = {{0.0f, 0.0f, 0.0f, 0.0f}};
            float rel[3];
            for (uint32_t c = 0; c < 3; ++c)
                rel[c] = e.position[c] - draw.lightWorld[12 + c];
            Vec4 local{{0.0f, 0.0f, 0.0f, e.range != 0.0f ? -1.0f / e.range : 0.0f}};
            for (uint32_t row = 0; row < 3; ++row)
                local.v[row] = draw.lightWorld[row * 4 + 0] * rel[0] + draw.lightWorld[row * 4 + 1] * rel[1] +
                               draw.lightWorld[row * 4 + 2] * rel[2];
            out[4] = local;
            out[5] = {{0.0f, 0.0f, 0.0f, e.range * e.range}};
            return;
        }
        for (uint32_t i = 0; i < 3; ++i)
        {
            const bool present = i < e.lightCount;
            out[1 + i] = {{present ? e.color[i][0] : 0.0f, present ? e.color[i][1] : 0.0f,
                           present ? e.color[i][2] : 0.0f, 0.0f}};
            Vec4 direction{{0.0f, 0.0f, 0.0f, 0.0f}};
            if (present)
                for (uint32_t row = 0; row < 3; ++row)
                    direction.v[row] = draw.lightWorld[row * 4 + 0] * e.toLight[i][0] +
                                       draw.lightWorld[row * 4 + 1] * e.toLight[i][1] +
                                       draw.lightWorld[row * 4 + 2] * e.toLight[i][2];
            out[4 + i] = direction;
        }
    }

    // Program 0x139, the environ tex gen (0x09c8..0x0bd8), takes the vert
    // and its normal through the lighting matrix W (qw676..679) and then
    // the material's rows M (qw691..693), the eye (qw698) through M alone,
    // and reflects the vert-to-eye vector about the normal:
    //   v = E.M - (p.W).M,  n' = n.W.M,  r = 2n'(n'.v) - v
    //   uv = r.xy * 0.5 / |v| + (0.5, 0.5)
    // The block holds W.M as three rows, then (E - W's position).M, so
    // v = [3] - p.[0..2].
    inline void writeEnvTexGen(const DrawCall &draw, const float eye[3], Vec4 *out)
    {
        const Matrix &w = draw.lightWorld;
        const float(&m)[3][3] = draw.material.envRows;
        for (uint32_t r = 0; r < 3; ++r)
        {
            out[r] = {{0.0f, 0.0f, 0.0f, 0.0f}};
            for (uint32_t c = 0; c < 3; ++c)
                out[r].v[c] = w[r * 4 + 0] * m[0][c] + w[r * 4 + 1] * m[1][c] + w[r * 4 + 2] * m[2][c];
        }
        out[3] = {{0.0f, 0.0f, 0.0f, 0.0f}};
        for (uint32_t c = 0; c < 3; ++c)
            for (uint32_t k = 0; k < 3; ++k)
                out[3].v[c] += (eye[k] - w[12 + k]) * m[k][c];
        // w: what the normal is scaled back by, the matrix's own scale,
        // where the position keeps it (a guitar drawn at 5 times its
        // size reflects wildly otherwise).
        const float length = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
        out[3].v[3] = length > 1e-6f ? 1.0f / length : 1.0f;
    }

    // Program 0x410, the projected tex gen (0x2080..0x21b0), takes the
    // vert through the lighting matrix W (qw676..679) and the material's
    // rows and offset M (qw691..694), and keeps x and y:
    //   uv = ((p.W).M).xy
    // The block holds W.M as three rows, then W's position through M.
    inline void writeProjTexGen(const DrawCall &draw, Vec4 *out)
    {
        const Matrix &w = draw.lightWorld;
        const float(&m)[4][3] = draw.material.projRows;
        for (uint32_t r = 0; r < 4; ++r)
        {
            out[r] = {{0.0f, 0.0f, 0.0f, 0.0f}};
            for (uint32_t c = 0; c < 3; ++c)
                out[r].v[c] = w[r * 4 + 0] * m[0][c] + w[r * 4 + 1] * m[1][c] + w[r * 4 + 2] * m[2][c] +
                              (r == 3 ? m[3][c] : 0.0f);
        }
    }

    // Program 0x347, the sphere tex gen (0x347..0x368), takes the normal
    // through the lighting matrix's rotation W (qw676..678) and the rows
    // G (qw691..693), keeps x and y and adds the offset (qw694):
    //   uv = (n.W.G).xy + offset
    // The block holds W.G as three rows, then the offset.
    inline void writeSphereTexGen(const DrawCall &draw, Vec4 *out)
    {
        const Matrix &w = draw.lightWorld;
        const float(&g)[4][3] = draw.material.sphereRows;
        for (uint32_t r = 0; r < 3; ++r)
        {
            out[r] = {{0.0f, 0.0f, 0.0f, 0.0f}};
            for (uint32_t c = 0; c < 3; ++c)
                out[r].v[c] = w[r * 4 + 0] * g[0][c] + w[r * 4 + 1] * g[1][c] + w[r * 4 + 2] * g[2][c];
        }
        out[3] = {{g[3][0], g[3][1], g[3][2], 0.0f}};
    }

    inline PushConstants meshPush(const DrawCall &draw, const Camera &camera, const Matrix &projection,
                                  const std::vector<int32_t> &vectorTables, uint32_t mode, uint32_t blend,
                                  bool x360, uint32_t finer)
    {
        const Material &material = draw.material;
        PushConstants push{};
        push.boneBase = push.lightBase = push.envBase = push.fogBase = -1;
        push.textBase = material.vectorTable >= 0 && static_cast<size_t>(material.vectorTable) < vectorTables.size()
                            ? vectorTables[static_cast<size_t>(material.vectorTable)]
                            : -1;
        const Matrix mvp = draw.screen ? draw.world : multiply(draw.world, projection);
        std::memcpy(push.mvp, mvp.data(), sizeof(push.mvp));
        std::memcpy(push.matColor, material.color, sizeof(push.matColor));
        push.flags = mode;
        if (material.prelit)
            push.flags |= kFlagPrelit;
        // A src-alpha blend without alpha_cut tests alpha the same way but
        // still writes Z where it fails (TEST 0x200d, PsMat::Update
        // 0x19d10c), leaving colour and the alpha bit alone. With no Z to
        // write that is alpha_cut's discard. With Z to write the fragment
        // is kept: its alpha of 0 leaves the colour, but it sets or
        // clears the bit where retail leaves it.
        const bool noZWrite = material.zMode == milo::mat::kZDisable || material.zMode == milo::mat::kZTransparent;
        // A 360 Mat that blends by alpha and writes depth (a guitar's
        // strings, lines on a clear card over its neck) leaves no depth
        // where it is clear: what is drawn later behind the card shows.
        if (material.alphaCut || (blend == milo::mat::kBlendSrcAlpha && (noZWrite || x360)))
            push.flags |= kFlagAlphaCut;
        // A guitar's strings are drawn straight after it, before the
        // room behind: a texel blended there mixes with the cleared
        // picture, black, and its depth keeps the room out. They are
        // drawn by coverage and not blended: the strings alone, by their
        // mesh's name, as a venue's glow card of the same Mat state is
        // faint all over and would come out a grey block.
        if (x360 && blend == milo::mat::kBlendSrcAlpha && !noZWrite && draw.strings)
            push.flags |= kFlagCutHalf;
        // A crowd card's outline, cut at the GS's 1, runs along its
        // sheet's texels; cut at a half it runs between them, straight
        // where the sheet is drawn larger than it is.
        if (material.renderTarget != 0u && finer > 1u)
            push.flags |= kFlagCutHalf;
        if (blend == milo::mat::kBlendSrc && !material.alphaWrite)
            push.flags |= kFlagSetAlpha;
        // Intensify raises a textured pass's rgb scale from 128 to 255.
        if ((material.texture || material.renderTarget != 0u) && material.intensify)
            push.flags |= kFlagIntensify;
        push.flags |= (draw.skinBones - 1u) << kSkinBonesShift;
        if (material.highlight)
            push.flags |= kFlagHighlight;
        if (material.add16)
            push.flags |= kFlagAdd16;
        // A draw on the screen has no camera and nothing to clip.
        if (!draw.screen)
            push.flags |= static_cast<uint32_t>(std::clamp(camera.zRange[0], 0.0f, 1.0f) * 200.0f + 0.5f)
                          << kZStartShift;
        if (material.sphere)
            push.flags |= kFlagSphere;
        if (material.spread)
            push.flags |= kFlagSpread;
        if (material.texGen == milo::mat::kTexGenProjected)
            push.flags |= kFlagProjected;
        std::memcpy(push.uvRows, material.uvXfm, sizeof(push.uvRows));
        std::memcpy(push.uvOffset, material.uvXfm + 4, sizeof(push.uvOffset));
        return push;
    }
}
