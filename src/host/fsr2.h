#pragma once

#include "render/frame.h"

#include <volk.h>

#include <memory>

typedef struct VmaAllocator_T *VmaAllocator;

namespace gh2
{
    // FSR 2.2.1 with low-resolution motion, reversed depth and LDR input.
    // The returned view is the input to the existing RCAS pass.
    class Fsr2
    {
    public:
        Fsr2();
        ~Fsr2();
        void reset();
        static bool supported(VkPhysicalDevice gpu, uint32_t queueFamily);
        bool initialize(VkDevice device, VmaAllocator allocator, VkPipelineCache cache, uint32_t slots,
                        VkExtent2D input, VkExtent2D output);
        VkImageView dispatch(VkCommandBuffer cmd, uint32_t slot, VkImageView color, VkImageView depth,
                             VkImageView motion, const Camera &camera, const Matrix &reproject, const float jitter[2],
                             uint32_t phases, bool resetHistory);

    private:
        struct State;
        std::unique_ptr<State> m_state;
    };
}
