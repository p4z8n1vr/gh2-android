#include "host/gles_renderer.h"

#include "host/mesh_params.h"
#include "host/perf.h"
#include "render/vector_fonts.h"

#include <GLES3/gl31.h>
#include <GLES2/gl2ext.h>

#include <bit>
#include <iostream>
#include <string_view>
#include <unordered_map>

namespace gh2
{
    namespace
    {
#include "gles_shaders.h"

        bool check(const char *operation)
        {
            GLenum error = glGetError();
            if (!error)
                return true;
            do
                std::cerr << "[gles] " << operation << " error " << error << std::endl;
            while ((error = glGetError()));
            return false;
        }

        bool attach(GLuint program, GLenum type, const char *source)
        {
            const GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint ok = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (ok)
                glAttachShader(program, shader);
            else
            {
                char log[2048]{};
                glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
                std::cerr << "[gles] compile " << log << std::endl;
            }
            glDeleteShader(shader);
            return ok;
        }

        bool linkProgram(GLuint &program, const char *vertex, const char *fragment)
        {
            program = glCreateProgram();
            if (!attach(program, GL_VERTEX_SHADER, vertex) || !attach(program, GL_FRAGMENT_SHADER, fragment))
                return false;
            glLinkProgram(program);
            GLint ok = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &ok);
            if (!ok)
            {
                char log[2048]{};
                glGetProgramInfoLog(program, sizeof(log), nullptr, log);
                std::cerr << "[gles] link " << log << std::endl;
                return false;
            }
            return true;
        }

        float supportedAnisotropy(int requested)
        {
            GLint count = 0;
            glGetIntegerv(GL_NUM_EXTENSIONS, &count);
            for (GLint i = 0; i < count; ++i)
            {
                const auto *name = reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS, i));
                if (name && std::string_view(name) == "GL_EXT_texture_filter_anisotropic")
                {
                    GLfloat limit = 1.0f;
                    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &limit);
                    return std::min(float(requested), limit);
                }
            }
            return 1.0f;
        }

        void wrap(bool repeat)
        {
            const GLint mode = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, mode);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, mode);
        }

        GLuint texture(int width, int height, const uint8_t *pixels)
        {
            GLuint name;
            glGenTextures(1, &name);
            glBindTexture(GL_TEXTURE_2D, name);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            wrap(false);
            return name;
        }

        // Row zero is the top of the game picture, including texture uploads and
        // camera viewports. Flip only when presenting to the Android surface.
        struct Target
        {
            int width = 0, height = 0, samples = 0;
            GLuint fbo = 0, color = 0, depth = 0, multisample = 0, resolved = 0;
            bool used = false, sampled = false;

            void destroy()
            {
                glDeleteFramebuffers(1, &fbo);
                glDeleteFramebuffers(1, &resolved);
                glDeleteRenderbuffers(1, &depth);
                glDeleteRenderbuffers(1, &multisample);
                glDeleteTextures(1, &color);
                *this = {};
            }

            bool resize(int w, int h, int count, bool withDepth = true)
            {
                if (width == w && height == h && samples == count)
                    return true;
                destroy();
                glGenFramebuffers(1, &fbo);
                glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                color = texture(w, h, nullptr);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
                if (count > 1)
                {
                    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                        return false;
                    resolved = fbo;
                    glGenFramebuffers(1, &fbo);
                    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                    glGenRenderbuffers(1, &multisample);
                    glBindRenderbuffer(GL_RENDERBUFFER, multisample);
                    glRenderbufferStorageMultisample(GL_RENDERBUFFER, count, GL_RGBA8, w, h);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, multisample);
                }
                if (withDepth)
                {
                    glGenRenderbuffers(1, &depth);
                    glBindRenderbuffer(GL_RENDERBUFFER, depth);
                    glRenderbufferStorageMultisample(GL_RENDERBUFFER, count > 1 ? count : 0, GL_DEPTH24_STENCIL8, w, h);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
                }
                if (!check("framebuffer") || glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                    return false;
                width = w;
                height = h;
                samples = count;
                return true;
            }

            void clear(const float *rgba)
            {
                glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                glDepthMask(GL_TRUE);
                glClearDepthf(0);
                glClearStencil(rgba[3] >= 1.f);
                glClearColor(rgba[0], rgba[1], rgba[2], rgba[3]);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
            }

            void resolve()
            {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
                if (!resolved)
                    return;
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolved);
                glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, resolved);
            }

            void display(int x, int y, int w, int h)
            {
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, resolved ? resolved : fbo);
                glBlitFramebuffer(0, 0, width, height, x, y + h, x + w, y, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            }
        };

        void materialState(const Material &m)
        {
            using namespace milo::mat;
            glDepthMask(m.zMode != kZDisable && m.zMode != kZTransparent);
            glDepthFunc(m.zMode == kZDisable || m.zMode == kZForce ? GL_ALWAYS :
                        m.zMode == kZNormal ? GL_GREATER : GL_GEQUAL);
            glStencilFunc(m.destAlphaTest ? GL_EQUAL : GL_ALWAYS, m.destAlphaTest ? 0 : 1, 1);
            glStencilOp(GL_KEEP, GL_KEEP, m.alphaWrite ? GL_ZERO : m.destAlphaTest ? GL_INCR : GL_REPLACE);
            if (m.blend == kBlendSrc)
            {
                glDisable(GL_BLEND);
                return;
            }
            glEnable(GL_BLEND);
            const bool dest = m.blend == kBlendDest;
            const bool alpha = m.blend == kBlendSrcAlpha || m.blend == kBlendSrcAlphaAdd;
            glBlendFuncSeparate(dest ? GL_ZERO : alpha ? GL_SRC_ALPHA : GL_ONE,
                                m.blend == kBlendSrcAlpha ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE,
                                dest ? GL_ZERO : GL_ONE, dest || !m.alphaWrite ? GL_ONE : GL_ZERO);
            glBlendEquationSeparate(m.blend == kBlendSubtract ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD,
                                    dest || m.alphaWrite ? GL_FUNC_ADD : GL_MAX);
        }

        struct Mesh
        {
            std::weak_ptr<const MeshData> source;
            GLuint vertices = 0, indices = 0;

            void bind(const std::shared_ptr<const MeshData> &data)
            {
                if (!vertices)
                {
                    glGenBuffers(1, &vertices);
                    glGenBuffers(1, &indices);
                }
                glBindBuffer(GL_ARRAY_BUFFER, vertices);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices);
                if (data->transient || source.expired())
                {
                    const GLenum usage = data->transient ? GL_STREAM_DRAW : GL_STATIC_DRAW;
                    glBufferData(GL_ARRAY_BUFFER, data->verts.size() * sizeof(Vertex), data->verts.data(), usage);
                    glBufferData(GL_ELEMENT_ARRAY_BUFFER, data->indices.size() * sizeof(uint16_t), data->indices.data(), usage);
                    source = data;
                }
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
                glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, color));
                glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, uv));
                glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, normal));
            }

            void destroy()
            {
                glDeleteBuffers(1, &vertices);
                glDeleteBuffers(1, &indices);
            }
        };

        struct Image
        {
            std::weak_ptr<const TextureData> source;
            GLuint name = 0;
            int storedLevel = 0;
            GLint minFilter = GL_LINEAR;
            bool generated = false;
            bool filtered = false;

            void upload(const std::shared_ptr<const TextureData> &data)
            {
                source = data;
                int w = data->width, h = data->height;
                name = texture(w, h, data->rgba.data());
                for (const auto &mip : data->mips)
                {
                    w = std::max(w / 2, 1);
                    h = std::max(h / 2, 1);
                    if (mip.size() < size_t(w) * h * 4)
                        break;
                    glTexImage2D(GL_TEXTURE_2D, ++storedLevel, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, mip.data());
                }
                if (storedLevel)
                {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, storedLevel);
                    minFilter = data->smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST;
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
                }
            }

            void setAnisotropy(const TextureData &data, float level)
            {
                if (filtered == (level > 1.0f))
                    return;
                filtered = level > 1.0f;
                glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, level);
                if (filtered)
                {
                    const int last = std::bit_width(std::max(data.width, data.height)) - 1;
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, last);
                    // Generate only the missing levels, starting from the game's
                    // smallest image. Keep them for later draws of this texture.
                    if (!generated && storedLevel < last)
                    {
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, storedLevel);
                        glGenerateMipmap(GL_TEXTURE_2D);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
                        generated = true;
                    }
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                }
                else
                {
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, storedLevel);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
                }
            }

            void destroy() { glDeleteTextures(1, &name); }
        };
    }

    struct GlesRenderer::State
    {
        GLuint program = 0, vao = 0, white = 0;
        GLuint uniforms = 0, data = 0, fonts = 0;
        int samples = 1, stride = 0;
        float anisotropy = 1.0f;
        Target screen, picture, overlay;
        Filters filters;
        GLuint filterProgram = 0;
        GLint filterParams = -1;
        Target aa[2], scaled, sharpened;
        Target *result = &screen;
        uint32_t turn = 1; // Match Vulkan frame serials.
        bool historyValid = false;
        Mesh transient;
        std::unordered_map<const MeshData *, Mesh> meshes;
        std::unordered_map<const TextureData *, Image> images;
        std::unordered_map<uint32_t, Target> targets;
        std::vector<int32_t> tables;
        std::vector<uint32_t> words;
        std::vector<Vec4> blocks;
        std::vector<uint8_t> pushes;

        bool lost = false;

        ~State()
        {
            if (lost)
                return;
            screen.destroy();
            for (auto &image : aa)
                image.destroy();
            scaled.destroy();
            sharpened.destroy();
            glDeleteProgram(filterProgram);
            picture.destroy();
            overlay.destroy();
            transient.destroy();
            for (auto &[key, mesh] : meshes)
                mesh.destroy();
            for (auto &[key, image] : images)
                image.destroy();
            for (auto &[key, target] : targets)
                target.destroy();
            glDeleteTextures(1, &white);
            glDeleteBuffers(1, &uniforms);
            glDeleteBuffers(1, &data);
            glDeleteBuffers(1, &fonts);
            glDeleteVertexArrays(1, &vao);
            glDeleteProgram(program);
        }

        bool filter(int width, int height)
        {
            result = &screen;
            if (!filters.enabled())
                return true;
            glUseProgram(filterProgram);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_STENCIL_TEST);
            glDisable(GL_BLEND);
            const auto pass = [&](Filters::Pass mode, Target &out, int w, int h, GLuint history = 0) {
                if (!out.resize(w, h, 1, false))
                    return false;
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, out.fbo);
                glViewport(0, 0, w, h);
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, history ? history : white);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, result->color);
                glUniform3f(filterParams, float(mode), history ? 1.f : 0.f, float(filters.quality));
                glDrawArrays(GL_TRIANGLES, 0, 3);
                result = &out;
                return true;
            };
            if (filters.temporal)
            {
                const GLuint previous = historyValid ? aa[(turn & 1) ^ 1].color : 0;
                if (!pass(Filters::Temporal, aa[turn & 1], screen.width, screen.height, previous))
                    return false;
                historyValid = true;
                ++turn;
            }
            else if (filters.fxaa && !pass(Filters::Fxaa, aa[0], screen.width, screen.height))
                return false;
            if (filters.fsr && (!pass(Filters::Easu, scaled, width, height) ||
                                !pass(Filters::Rcas, sharpened, width, height)))
                return false;
            glUseProgram(program);
            glEnable(GL_DEPTH_TEST);
            glEnable(GL_STENCIL_TEST);
            return true;
        }

        void updateFonts()
        {
            std::vector<std::vector<uint32_t>> fresh;
            vector_fonts::tablesSince(tables.size(), fresh);
            if (!words.empty() && fresh.empty())
                return;
            if (words.empty())
            {
                words = vector_fonts::glyphs();
                if (words.empty())
                    words.push_back(0);
            }
            for (const auto &table : fresh)
            {
                tables.push_back(static_cast<int32_t>(words.size()));
                words.insert(words.end(), table.begin(), table.end());
            }
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, fonts);
            glBufferData(GL_SHADER_STORAGE_BUFFER, words.size() * sizeof(uint32_t), words.data(), GL_STATIC_DRAW);
        }

        Vec4 *allocate(int32_t &base, size_t count)
        {
            base = static_cast<int32_t>(blocks.size());
            blocks.resize(blocks.size() + count);
            return blocks.data() + base;
        }

        void prepare(const Frame &frame, uint32_t finer)
        {
            updateFonts();
            const float dx = (Filters::halton(turn % filters.phases() + 1, 2) - 0.5f) * 2.f / screen.width;
            const float dy = (Filters::halton(turn % filters.phases() + 1, 3) - 0.5f) * 2.f / screen.height;
            std::vector<Matrix> projections;
            for (const Camera &cam : frame.cameras)
                projections.push_back(viewProjection(cam, frame.yRatio));
            blocks.resize(1);
            pushes.resize(frame.draws.size() * stride);
            for (size_t i = 0; i < frame.draws.size(); ++i)
            {
                const DrawCall &draw = frame.draws[i];
                if (draw.camera >= frame.cameras.size() || draw.shadowCaster || !draw.mesh)
                    continue;
                const Camera &camera = frame.cameras[draw.camera];
                const Material &m = draw.material;
                PushConstants pc = meshPush(draw, camera, projections[draw.camera], tables, colorMode(draw),
                                            m.blend, false, finer);
                // ES viewports use integer coordinates. Shift clip space instead,
                // leaving screen-space UI and render-to-texture cameras alone.
                if (filters.temporal && !draw.screen && !camera.target)
                    for (int j = 0; j < 16; j += 4)
                    {
                        pc.mvp[j] += dx * pc.mvp[j + 3];
                        pc.mvp[j + 1] += dy * pc.mvp[j + 3];
                    }
                if (draw.skinned)
                    std::memcpy(allocate(pc.boneBase, sizeof(draw.bones) / sizeof(Vec4)), draw.bones.data(), sizeof(draw.bones));
                if (m.useEnviron)
                    writeLighting(draw, allocate(pc.lightBase, 7));
                if (m.sphere)
                    writeSphereTexGen(draw, allocate(pc.envBase, 4));
                else if (m.texGen == milo::mat::kTexGenProjected)
                    writeProjTexGen(draw, allocate(pc.envBase, 4));
                else if (m.texGen == milo::mat::kTexGenEnviron)
                    writeEnvTexGen(draw, camera.eye, allocate(pc.envBase, 4));
                const Environ &e = draw.environment;
                if (!draw.screen && m.fogPass && e.fog && e.fogStart != e.fogEnd)
                {
                    Vec4 *fog = allocate(pc.fogBase, 2);
                    fog[0] = {{e.fogStart, e.fogEnd, 0, 0}};
                    fog[1] = {{e.fogColor[0], e.fogColor[1], e.fogColor[2], 0}};
                }
                std::memcpy(pushes.data() + i * stride, &pc, sizeof(pc));
            }
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, data);
            glBufferData(GL_SHADER_STORAGE_BUFFER, blocks.size() * sizeof(Vec4), blocks.data(), GL_STREAM_DRAW);
            glBindBuffer(GL_UNIFORM_BUFFER, uniforms);
            glBufferData(GL_UNIFORM_BUFFER, pushes.size(), pushes.data(), GL_STREAM_DRAW);
        }

        bool bindTexture(const DrawCall &draw, const Camera &camera)
        {
            const Material &m = draw.material;
            if (m.renderTarget)
            {
                auto it = targets.find(m.renderTarget);
                if (it == targets.end() || !it->second.used)
                    return false;
                it->second.sampled = true;
                glBindTexture(GL_TEXTURE_2D, it->second.color);
            }
            else if (m.texture)
            {
                const auto &t = m.texture;
                if (!t->width || !t->height || t->rgba.size() < size_t(t->width) * t->height * 4)
                    return false;
                Image &image = images[t.get()];
                if (!image.name)
                    image.upload(t);
                else
                    glBindTexture(GL_TEXTURE_2D, image.name);
                if (anisotropy > 1.0f)
                    image.setAnisotropy(*t, useAnisotropy(draw, camera) ? anisotropy : 1.0f);
            }
            else
                glBindTexture(GL_TEXTURE_2D, white);
            wrap(m.texWrap);
            return true;
        }

        bool copy(const Frame::ScreenCopy &region, const Frame &frame)
        {
            const float sx = float(screen.width) / frame.width, sy = float(screen.height) / frame.height;
            const int x = std::lround(region.x * sx), y = std::lround(region.y * sy);
            const int w = std::lround((region.x + float(region.width)) * sx) - x;
            const int h = std::lround((region.y + float(region.height)) * sy) - y;
            if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > screen.width || y + h > screen.height)
                return true;
            Target &dest = targets[region.tex];
            if (!dest.resize(w, h, 1))
                return false;
            screen.resolve();
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dest.fbo);
            glBlitFramebuffer(x, y, x + w, y + h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            dest.used = dest.sampled = true;
            return true;
        }
    };

    GlesRenderer::GlesRenderer() = default;
    GlesRenderer::~GlesRenderer() = default;

    void GlesRenderer::contextLost()
    {
        if (state)
            state->lost = true;
        state.reset();
    }

    bool GlesRenderer::initialize(int samples, Filters filters, int anisotropy)
    {
        std::cerr << "[gles] " << glGetString(GL_VERSION) << " on " << glGetString(GL_RENDERER) << std::endl;
        state = std::make_unique<State>();
        State &s = *state;
        s.filters = filters;
        if (anisotropy > 1)
        {
            s.anisotropy = supportedAnisotropy(anisotropy);
            std::cerr << "[gles] anisotropy " << s.anisotropy << "x (requested " << anisotropy << "x)" << std::endl;
        }
        if (!linkProgram(s.program, vert, frag))
            return false;
        if (filters.enabled())
        {
            if (!linkProgram(s.filterProgram, filter_vert, filter_frag))
                return false;
            s.filterParams = glGetUniformLocation(s.filterProgram, "filterParams");
        }
        GLint maxSamples = 1, alignment = 1;
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);
        s.samples = std::clamp(samples, 1, maxSamples);
        s.stride = (sizeof(PushConstants) + alignment - 1) / alignment * alignment;
        glGenVertexArrays(1, &s.vao);
        glBindVertexArray(s.vao);
        for (GLuint i = 0; i < 4; ++i)
            glEnableVertexAttribArray(i);
        glGenBuffers(1, &s.uniforms);
        glGenBuffers(1, &s.data);
        glGenBuffers(1, &s.fonts);
        const uint8_t pixel[] = {255, 255, 255, 255};
        s.white = texture(1, 1, pixel);
        glUseProgram(s.program);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_STENCIL_TEST);
        glStencilMask(1);
        return check("initialize");
    }

    bool GlesRenderer::draw(const Frame &frame, int outputWidth, int outputHeight)
    {
        State &s = *state;
        const int width = s.filters.inputSize(outputWidth), height = s.filters.inputSize(outputHeight);
        if (s.screen.width != width || s.screen.height != height ||
            s.result->width != outputWidth || s.result->height != outputHeight)
            s.historyValid = false;
        if (!s.screen.resize(width, height, s.samples))
        {
            if (s.samples == 1 || !s.screen.resize(width, height, 1))
                return false;
            s.samples = 1;
            std::cerr << "[gles] MSAA unavailable at this resolution" << std::endl;
        }
        s.screen.clear(frame.clear);
        auto expired = [](auto &entry) {
            if (!entry.second.source.expired())
                return false;
            entry.second.destroy();
            return true;
        };
        std::erase_if(s.meshes, expired);
        std::erase_if(s.images, expired);
        for (auto &[key, target] : s.targets)
            target.used = false;
        const uint32_t finer = std::clamp((height + 479) / 480, 1, 4);
        s.prepare(frame, finer);
        size_t copy = 0;
        for (size_t i = 0; i < frame.draws.size(); ++i)
        {
            while (copy < frame.copies.size() && frame.copies[copy].before == i)
                if (!s.copy(frame.copies[copy++], frame))
                    return false;
            const DrawCall &draw = frame.draws[i];
            if (!draw.mesh || draw.shadowCaster || draw.camera >= frame.cameras.size() || draw.mesh->indices.empty())
                continue;
            const Camera &camera = frame.cameras[draw.camera];
            Target &dest = camera.target ? s.targets[camera.target] : s.screen;
            if (camera.target)
            {
                if (!camera.targetWidth || !camera.targetHeight || camera.target == draw.material.renderTarget)
                    continue;
                if (!dest.used || dest.sampled)
                {
                    if (!dest.resize(camera.targetWidth * finer, camera.targetHeight * finer, 1))
                        return false;
                    const float transparent[4]{};
                    dest.clear(transparent);
                    dest.used = true;
                    dest.sampled = false;
                }
            }
            const float *r = camera.rect;
            if (r[2] <= 0 || r[3] <= 0 || !s.bindTexture(draw, camera))
                continue;
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dest.fbo);
            glViewport(std::lround(r[0] * dest.width), std::lround(r[1] * dest.height),
                       std::lround(r[2] * dest.width), std::lround(r[3] * dest.height));
            materialState(draw.material);
            glBindBufferRange(GL_UNIFORM_BUFFER, 0, s.uniforms, i * s.stride, sizeof(PushConstants));
            Mesh &mesh = draw.mesh->transient ? s.transient : s.meshes[draw.mesh.get()];
            mesh.bind(draw.mesh);
            glDrawElements(GL_TRIANGLES, draw.mesh->indices.size(), GL_UNSIGNED_SHORT, nullptr);
        }
        std::erase_if(s.targets, [](auto &entry) {
            if (entry.second.used)
                return false;
            entry.second.destroy();
            return true;
        });
        s.screen.resolve();
        return s.filter(outputWidth, outputHeight) && check("draw");
    }

    void GlesRenderer::readPixels(std::vector<uint8_t> &rgba)
    {
        const Target &t = *state->result;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, t.resolved ? t.resolved : t.fbo);
        rgba.resize(size_t(t.width) * t.height * 4);
        glReadPixels(0, 0, t.width, t.height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    }

    void GlesRenderer::present(int x, int y, int width, int height)
    {
        state->result->display(x, y, width, height);
    }

    void GlesRenderer::picture(const uint8_t *rgba, int width, int height, int x, int y, int w, int h,
                               bool overlay)
    {
        if (!overlay)
            state->historyValid = false;
        Target &t = overlay ? state->overlay : state->picture;
        if (!t.resize(width, height, 1, false))
            return;
        glBindTexture(GL_TEXTURE_2D, t.color);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        if (!overlay)
        {
            t.display(x, y, w, h);
            return;
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, t.fbo);
        const perf::Panel panel{x, y, uint32_t(width), uint32_t(height)};
        panel.strips([&](int left, int top, int span, int rows) {
            glBlitFramebuffer(left, top, left + span, top + rows, x + left, y + h - top,
                              x + left + span, y + h - top - rows, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        });
    }
}
