#pragma once

#include "host/filters.h"
#include "render/frame.h"

namespace gh2
{
    // All calls including destruction belong to the thread with the current ES context.
    class GlesRenderer
    {
    public:
        GlesRenderer();
        ~GlesRenderer();
        bool initialize(int samples, Filters filters = {}, int anisotropy = 1);
        void contextLost();
        bool draw(const Frame &frame, int width, int height);
        void readPixels(std::vector<uint8_t> &rgba);
        void present(int x, int y, int width, int height);
        void picture(const uint8_t *rgba, int width, int height, int x, int y, int w, int h,
                     bool overlay = false);

    private:
        struct State;
        std::unique_ptr<State> state;
    };
}
