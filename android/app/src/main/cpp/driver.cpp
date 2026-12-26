// SDL loads this library only when the player selects a private Adreno driver.
// Forward SDL's instance and surface calls through the same loader as volk.
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <adrenotools/driver.h>
#include <dlfcn.h>

namespace
{
    PFN_vkGetInstanceProcAddr getProc = nullptr;
}

extern "C" __attribute__((visibility("default")))
bool gh2OpenVulkan(const char *nativeDir, const char *driverDir, const char *library)
{
    // The loader and its dispatch tables must outlive all Vulkan surfaces.
    void *loader = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, ADRENOTOOLS_DRIVER_CUSTOM,
                                              nullptr, nativeDir, driverDir, library, nullptr, nullptr);
    if (!loader)
        return false;
    getProc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(loader, "vkGetInstanceProcAddr"));
    return getProc && getProc(VK_NULL_HANDLE, "vkCreateInstance");
}

extern "C" __attribute__((visibility("default")))
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char *name)
{
    return getProc ? getProc(instance, name) : nullptr;
}
