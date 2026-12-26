#include "host/gles_renderer.h"
#include "host/renderer.h"
#include "render/camera.h"
#include "render/vector_fonts.h"

#include <EGL/egl.h>
#include <GLES3/gl31.h>

#include <cassert>
#include <iostream>

namespace gh2::vector_fonts
{
    const std::vector<uint32_t> &glyphs()
    {
        static const std::vector<uint32_t> empty;
        return empty;
    }
    void tablesSince(size_t, std::vector<std::vector<uint32_t>> &) {}
}

static void selection()
{
    using enum gh2::Renderer;
    auto check = [](gh2::Renderer choice, bool vk, bool gl, bool expected, std::vector<gh2::Renderer> order) {
        std::vector<gh2::Renderer> tried;
        const bool started = gh2::startRenderer(choice, [&](gh2::Renderer api) {
            tried.push_back(api);
            return api == Vulkan ? vk : gl;
        });
        assert(started == expected && tried == order);
    };
    check(Auto, true, true, true, {Vulkan});
    check(Auto, false, true, true, {Vulkan, OpenGL});
    check(Auto, false, false, false, {Vulkan, OpenGL});
    check(Vulkan, false, true, false, {Vulkan});
    check(OpenGL, true, true, true, {OpenGL});
    check(OpenGL, true, false, false, {OpenGL});
}

static void render(int samples)
{
    gh2::GlesRenderer renderer;
    assert(renderer.initialize(samples));
    gh2::Frame frame;
    frame.width = frame.height = 64;
    frame.clear[2] = 1;
    frame.cameras.emplace_back().view = gh2::identity();
    auto mesh = std::make_shared<gh2::MeshData>();
    for (int i = 0; i < 4; ++i)
    {
        gh2::Vertex v{};
        v.uv[0] = i % 2;
        v.uv[1] = i / 2;
        v.pos[0] = v.uv[0] * 2 - 1;
        v.pos[1] = v.uv[1] * 2 - 1;
        v.pos[2] = .5f;
        v.color[0] = v.color[3] = 1;
        mesh->verts.push_back(v);
    }
    mesh->indices = {0, 1, 2, 1, 2, 3};
    gh2::DrawCall quad;
    quad.world = gh2::identity();
    quad.mesh = mesh;
    quad.screen = true;
    quad.material.prelit = true;
    std::vector<uint8_t> pixels;
    auto expect = [&](int size, int channel) {
        assert(renderer.draw(frame, size, size));
        renderer.readPixels(pixels);
        assert(pixels.size() == size_t(size * size * 4));
        for (int c = 0; c < 3; ++c)
            assert(pixels[(size * size / 4 + size / 2) * 4 + c] == (channel == c ? 255 : 0));
    };
    expect(64, 2);
    frame.cameras[0].rect[3] = .5f;
    frame.draws.push_back(quad);
    expect(64, 0);
    assert(pixels[(48 * 64 + 32) * 4 + 2] == 255);
    renderer.present(0, 0, 64, 64);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glReadPixels(32, 48, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    assert(pixels[0] == 255 && pixels[2] == 0);
    frame.cameras[0].rect[3] = 1;
    quad.material.prelit = false;
    auto green = std::make_shared<gh2::TextureData>();
    green->width = green->height = 1;
    green->rgba = {0, 255, 0, 255};
    quad.material.texture = green;
    quad.world[14] = -.25f;
    frame.draws.push_back(quad);
    expect(64, 0); // Further away than the red quad.
    frame.draws.back().world[14] = .25f;
    expect(64, 1);

    frame.cameras.emplace_back().target = 7;
    frame.cameras[1].targetWidth = frame.cameras[1].targetHeight = 32;
    frame.draws = {quad, quad};
    frame.draws[0].camera = 1;
    frame.draws[1].material.texture.reset();
    frame.draws[1].material.renderTarget = 7;
    expect(96, 1);
    frame.copies.push_back({2, gh2::kScreenCopyTex, 0, 0, 64, 64});
    auto red = quad;
    red.material.texture.reset();
    red.material.prelit = true;
    red.world = gh2::identity();
    frame.draws.push_back(red);
    frame.draws.push_back(quad);
    frame.draws.back().material.texture.reset();
    frame.draws.back().material.renderTarget = gh2::kScreenCopyTex;
    frame.draws.back().world[14] = .25f;
    expect(64, 1);
    frame.draws = {quad};
    frame.draws.front().material.texture.reset();
    frame.draws.front().material.useEnviron = true;
    frame.draws.front().environment.ambient[0] = 1;
    expect(64, 0);
    renderer.picture(green->rgba.data(), 1, 1, 0, 0, 64, 64);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glReadPixels(32, 48, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    assert(pixels[0] == 0 && pixels[1] == 255);
    assert(glGetError() == GL_NO_ERROR);
}

int main()
{
    selection();
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(display, nullptr, nullptr));
    const EGLint attributes[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                                 EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint found;
    assert(eglChooseConfig(display, attributes, &config, 1, &found) && found);
    const EGLint size[] = {EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display, config, size);
    const EGLint version[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE};
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
    assert(eglMakeCurrent(display, surface, surface, context));
    render(1);
    render(4);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, context);
    eglDestroySurface(display, surface);
    eglTerminate(display);
    std::cout << "OpenGL ES framebuffer tests passed\n";
}
