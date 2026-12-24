#include "host/scene_renderer.h"
#include "dev/draw_dump.h"
#include "host/log.h"
#include "render/camera.h"
#include "render/vector_fonts.h"
#include "settings/settings.h"
#include "settings/video_options.h"
#include <vk_mem_alloc.h>
#include <cassert>
#include <iostream>
#include <cstdlib>
#include <string>
#include <utility>

// Feed the game renderer an isolated frame. Disable disk caches, font
// uploads and draw dumps for a repeatable pixel test.
namespace gh2
{
    static_assert(selectMsaa(1 | 4, 2) == 1);
    static_assert(selectMsaa(1 | 4, 16) == 4);
    static_assert(selectMsaa(1 | 4, 1, 1) == 4);
    static_assert(selectMsaa(1 | 4, 1, -1) == 4);
    static_assert(selectMsaa(1 | 4, 4, 1) == 1);
    static_assert(selectMsaa(1, 16, -1) == 1);
    int samples = 1;
    int msaaSamples()
    {
        return samples;
    }
    bool log::verbose()
    {
        return true;
    }
    void writeDrawDump(const Frame &, const PushConstants *, const Vec4 *, const char *, uint32_t) {}
    int settings::get(settings::Key)
    {
        return 0;
    }
    bool settings::hd(settings::Look)
    {
        return false;
    }
    std::string settings::besideSettings(const std::string &)
    {
        return "/dev/null";
    }
    const std::vector<uint32_t> &vector_fonts::glyphs()
    {
        static const std::vector<uint32_t> data(4);
        return data;
    }
    void vector_fonts::tablesSince(size_t, std::vector<std::vector<uint32_t>> &) {}
} // namespace gh2

static void check(VkResult status)
{
    if (status != VK_SUCCESS)
    {
        std::cerr << "Vulkan error " << status << "\n";
        std::abort();
    }
}

// Exercise the mobile fallback on drivers that also offer D32 shadows.
// Leave all allocations and drawing on the actual Vulkan driver.
static PFN_vkGetPhysicalDeviceImageFormatProperties queryFormat;
static VkResult VKAPI_CALL mobileFormats(VkPhysicalDevice gpu, VkFormat format, VkImageType type, VkImageTiling tiling,
                                         VkImageUsageFlags usage, VkImageCreateFlags flags, VkImageFormatProperties *out)
{
    if (format == VK_FORMAT_D32_SFLOAT)
        return VK_ERROR_FORMAT_NOT_SUPPORTED;
    const VkResult result = queryFormat(gpu, format, type, tiling, usage, flags, out);
    if (result == VK_SUCCESS)
        out->sampleCounts &= VK_SAMPLE_COUNT_1_BIT | VK_SAMPLE_COUNT_4_BIT;
    return result;
}

int main(int argc, char **argv)
{
    check(volkInitialize());
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo create{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    create.pApplicationInfo = &app;
    VkInstance instance;
    check(vkCreateInstance(&create, nullptr, &instance));
    volkLoadInstance(instance);
    uint32_t deviceCount = 0;
    check(vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr));
    assert(deviceCount);
    std::vector<VkPhysicalDevice> devices(deviceCount);
    check(vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data()));
    VkPhysicalDevice gpu = devices[0];
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(gpu, &properties);
    std::cout << "Vulkan renderer " << properties.deviceName << " max push constants "
              << properties.limits.maxPushConstantsSize << std::endl;
    uint32_t queueCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &queueCount, nullptr);
    std::vector<VkQueueFamilyProperties> queues(queueCount);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &queueCount, queues.data());
    uint32_t index = 0;
    while (index < queueCount && !(queues[index].queueFlags & VK_QUEUE_GRAPHICS_BIT))
        ++index;
    assert(index < queueCount);
    float priority = 1;
    VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueInfo.queueFamilyIndex = index;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &priority;
    VkDeviceCreateInfo deviceInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    VkDevice device;
    check(vkCreateDevice(gpu, &deviceInfo, nullptr, &device));
    volkLoadDevice(device);
    if (argc == 2 && std::string(argv[1]) == "--mobile")
    {
        queryFormat = vkGetPhysicalDeviceImageFormatProperties;
        vkGetPhysicalDeviceImageFormatProperties = mobileFormats;
        const auto modes = gh2::SceneRenderer::supportedSamples(gpu);
        assert(modes & VK_SAMPLE_COUNT_1_BIT);
        assert(!(modes & VK_SAMPLE_COUNT_2_BIT));
        gh2::samples = gh2::selectMsaa(modes, 4);
        std::cout << "Mobile formats, D16 shadows, MSAA " << gh2::samples << "x" << std::endl;
    }
    VkQueue queue;
    vkGetDeviceQueue(device, index, 0, &queue);

    VmaVulkanFunctions functions{};
    functions.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    functions.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    VmaAllocatorCreateInfo allocatorInfo{};
    allocatorInfo.instance = instance;
    allocatorInfo.device = device;
    allocatorInfo.physicalDevice = gpu;
    allocatorInfo.vulkanApiVersion = VK_API_VERSION_1_0;
    allocatorInfo.pVulkanFunctions = &functions;
    VmaAllocator allocator;
    check(vmaCreateAllocator(&allocatorInfo, &allocator));

    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.queueFamilyIndex = index;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    VkCommandPool pool;
    check(vkCreateCommandPool(device, &poolInfo, nullptr, &pool));
    VkCommandBufferAllocateInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    commandInfo.commandPool = pool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;
    VkCommandBuffer cmd;
    check(vkAllocateCommandBuffers(device, &commandInfo, &cmd));

    constexpr int width = 80, height = 60;
    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
    imageInfo.extent = {width, height, 1};
    imageInfo.mipLevels = imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.usage =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkImage target;
    VmaAllocation imageMemory;
    VmaAllocationCreateInfo allocationInfo{};
    allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
    check(vmaCreateImage(allocator, &imageInfo, &allocationInfo, &target, &imageMemory, nullptr));
    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = 4 * width * height;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkBuffer readback;
    VmaAllocation bufferMemory;
    allocationInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
    check(vmaCreateBuffer(allocator, &bufferInfo, &allocationInfo, &readback, &bufferMemory, nullptr));

    gh2::SceneRenderer renderer;
    assert(renderer.initialize(device, allocator, static_cast<VkSampleCountFlagBits>(gh2::samples), false));

    // A red triangle inside a blue rectangle. The scene first draws it in
    // screen coordinates, then through an orthographic camera. A nonzero
    // zRange checks the mobile near-plane discard without shaderClipDistance.
    gh2::Frame frame;
    frame.width = width;
    frame.height = height;
    frame.clear[2] = 0.8f;
    frame.cameras.emplace_back().view = gh2::identity();
    auto mesh = std::make_shared<gh2::MeshData>();
    for (auto point : {std::pair{-.65f, .7f}, std::pair{.65f, .7f}, std::pair{.0f, -.7f}})
    {
        gh2::Vertex vertex{};
        vertex.pos[0] = point.first;
        vertex.pos[1] = point.second;
        vertex.pos[2] = .5f;
        vertex.color[0] = vertex.color[3] = 1.0f;
        mesh->verts.push_back(vertex);
    }
    mesh->indices = {0, 1, 2};
    gh2::DrawCall draw;
    draw.mesh = mesh;
    draw.screen = true;
    draw.world = draw.lightWorld = gh2::identity();
    draw.material.prelit = true;
    draw.material.color[1] = draw.material.color[2] = 0;
    auto &camera = frame.cameras[0];
    camera.nearPlane = 2.0f;
    camera.farPlane = 10.0f;
    camera.zRange[0] = 0.5f;

    // Empty, on-screen, PS2 clipped, PS2 visible, HD visible, HD clipped.
    for (unsigned i = 1; i <= 6; i++)
    {
        frame.serial = i;
        if (i == 2)
            frame.draws.push_back(draw);
        if (i == 3)
        {
            frame.draws.front().screen = false;
            auto object = std::make_shared<gh2::MeshData>(*mesh);
            for (auto &vertex : object->verts)
            {
                vertex.pos[2] = -vertex.pos[1] * 0.75f;
                vertex.pos[1] = 1.0f;
            }
            frame.draws.front().mesh = object;
        }
        if (i == 4)
            frame.draws.front().world[13] = 2.0f;
        if (i == 5)
        {
            frame.hdLighting = true;
            frame.draws.front().material.shading = std::make_shared<gh2::Shading>();
        }
        if (i == 6)
            frame.draws.front().world[13] = 0.0f;

        check(vkResetCommandBuffer(cmd, 0));
        VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        check(vkBeginCommandBuffer(cmd, &beginInfo));
        assert(renderer.record(cmd, frame, target, width, height, i));
        VkBufferImageCopy copy{};
        copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        copy.imageSubresource.layerCount = 1;
        copy.imageExtent = imageInfo.extent;
        vkCmdCopyImageToBuffer(cmd, target, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1, &copy);
        VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0,
                             nullptr, 0, nullptr);
        check(vkEndCommandBuffer(cmd));
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &cmd;
        check(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
        check(vkQueueWaitIdle(queue));

        void *map;
        check(vmaMapMemory(allocator, bufferMemory, &map));
        check(vmaInvalidateAllocation(allocator, bufferMemory, 0, VK_WHOLE_SIZE));
        const auto *corner = static_cast<const uint8_t *>(map);
        auto *center = corner + 4 * (width * (height / 2) + width / 2);
        std::cout << "frame " << i << " corner " << static_cast<int>(corner[0]) << ","
                  << static_cast<int>(corner[1]) << "," << static_cast<int>(corner[2]) << " center "
                  << static_cast<int>(center[0]) << "," << static_cast<int>(center[1]) << ","
                  << static_cast<int>(center[2]) << std::endl;
        assert(corner[2] > 150 && corner[0] < 20);
        const bool clipped = i == 1 || i == 3 || i == 6;
        assert(clipped ? center[2] > 150 && center[0] < 20 : center[0] > 150 && center[2] < 30);
        vmaUnmapMemory(allocator, bufferMemory);
    }

    renderer.shutdown();
    vmaDestroyBuffer(allocator, readback, bufferMemory);
    vmaDestroyImage(allocator, target, imageMemory);
    vkDestroyCommandPool(device, pool, nullptr);
    vmaDestroyAllocator(allocator);
    vkDestroyDevice(device, nullptr);
    vkDestroyInstance(instance, nullptr);
}
