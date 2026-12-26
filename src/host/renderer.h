#pragma once

namespace gh2
{
    enum class Renderer { Auto, Vulkan, OpenGL };

    // A failed attempt must release its window before SDL Android can create another.
    inline bool startRenderer(Renderer choice, auto attempt)
    {
        if (choice != Renderer::OpenGL && attempt(Renderer::Vulkan))
            return true;
        return choice != Renderer::Vulkan && attempt(Renderer::OpenGL);
    }
}
