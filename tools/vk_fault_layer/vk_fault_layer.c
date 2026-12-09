/* VK_LAYER_ORDER1886_fault: a pass-through Vulkan layer for controlled device-loss tests (Pkg-1A).
 *
 * Every call goes to the next layer or the driver unchanged, until the file named by
 * ORDER1886_FAULT_TRIGGER exists. From then on vkWaitSemaphores (and its KHR alias) returns
 * VK_ERROR_DEVICE_LOST without calling the driver, which is what the application sees on a real
 * device loss. Nothing touches the GPU or the driver: the device stays healthy, so the
 * application's own handling (breadcrumbs, exit 23) is tested without hanging the hardware.
 * ORDER1886_FAULT_LOG=<file> records each injected result (the count shows whether the caller
 * retried). Only loaded when asked for (explicit layer, VK_INSTANCE_LAYERS); never packaged.
 *
 * Build: cc -O2 -shared -fPIC -Wall -Wextra -Werror vk_fault_layer.c -o libVkLayer_order1886_fault.so
 */
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <vulkan/vk_layer.h>
#include <vulkan/vulkan.h>

#define EXPORT __attribute__((visibility("default")))

static PFN_vkGetInstanceProcAddr next_gipa;
static PFN_vkGetDeviceProcAddr next_gdpa;
static PFN_vkWaitSemaphores next_wait;
static PFN_vkWaitSemaphoresKHR next_wait_khr;
static atomic_ulong injected;

static int armed(void) {
    const char *path = getenv("ORDER1886_FAULT_TRIGGER");
    struct stat st;
    return path && *path && stat(path, &st) == 0;
}

static VkResult inject(const char *name) {
    const unsigned long n = atomic_fetch_add(&injected, 1) + 1;
    const char *log = getenv("ORDER1886_FAULT_LOG");
    FILE *out = log && *log ? fopen(log, "a") : NULL;
    if (out) {
        fprintf(out, "%s -> VK_ERROR_DEVICE_LOST (injected #%lu)\n", name, n);
        fclose(out);
    }
    if (n == 1) {
        fprintf(stderr, "ORDER1886 fault layer: %s -> VK_ERROR_DEVICE_LOST\n", name);
        fflush(stderr);
    }
    return VK_ERROR_DEVICE_LOST;
}

static VKAPI_ATTR VkResult VKAPI_CALL WaitSemaphores(VkDevice device, const VkSemaphoreWaitInfo *info,
                                                     uint64_t timeout) {
    if (armed()) return inject("vkWaitSemaphores");
    return next_wait(device, info, timeout);
}

static VKAPI_ATTR VkResult VKAPI_CALL WaitSemaphoresKHR(VkDevice device,
                                                        const VkSemaphoreWaitInfo *info,
                                                        uint64_t timeout) {
    if (armed()) return inject("vkWaitSemaphoresKHR");
    return next_wait_khr(device, info, timeout);
}

static VKAPI_ATTR VkResult VKAPI_CALL CreateInstance(const VkInstanceCreateInfo *info,
                                                     const VkAllocationCallbacks *allocator,
                                                     VkInstance *instance) {
    VkLayerInstanceCreateInfo *link = (VkLayerInstanceCreateInfo *)info->pNext;
    while (link && !(link->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO &&
                     link->function == VK_LAYER_LINK_INFO)) {
        link = (VkLayerInstanceCreateInfo *)link->pNext;
    }
    if (!link) return VK_ERROR_INITIALIZATION_FAILED;
    next_gipa = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    link->u.pLayerInfo = link->u.pLayerInfo->pNext;
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)next_gipa(NULL, "vkCreateInstance");
    return create(info, allocator, instance);
}

static VKAPI_ATTR VkResult VKAPI_CALL CreateDevice(VkPhysicalDevice physical,
                                                   const VkDeviceCreateInfo *info,
                                                   const VkAllocationCallbacks *allocator,
                                                   VkDevice *device) {
    VkLayerDeviceCreateInfo *link = (VkLayerDeviceCreateInfo *)info->pNext;
    while (link && !(link->sType == VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO &&
                     link->function == VK_LAYER_LINK_INFO)) {
        link = (VkLayerDeviceCreateInfo *)link->pNext;
    }
    if (!link) return VK_ERROR_INITIALIZATION_FAILED;
    PFN_vkGetInstanceProcAddr gipa = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    next_gdpa = link->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    link->u.pLayerInfo = link->u.pLayerInfo->pNext;
    PFN_vkCreateDevice create = (PFN_vkCreateDevice)gipa(NULL, "vkCreateDevice");
    const VkResult result = create(physical, info, allocator, device);
    if (result == VK_SUCCESS) {
        next_wait = (PFN_vkWaitSemaphores)next_gdpa(*device, "vkWaitSemaphores");
        next_wait_khr = (PFN_vkWaitSemaphoresKHR)next_gdpa(*device, "vkWaitSemaphoresKHR");
    }
    return result;
}

EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device,
                                                                    const char *name);

static PFN_vkVoidFunction device_hook(const char *name) {
    if (!strcmp(name, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)vkGetDeviceProcAddr;
    if (!strcmp(name, "vkWaitSemaphores")) return next_wait ? (PFN_vkVoidFunction)WaitSemaphores : NULL;
    if (!strcmp(name, "vkWaitSemaphoresKHR"))
        return next_wait_khr ? (PFN_vkVoidFunction)WaitSemaphoresKHR : NULL;
    return NULL;
}

EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device,
                                                                    const char *name) {
    PFN_vkVoidFunction hook = device_hook(name);
    return hook ? hook : next_gdpa(device, name);
}

EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance,
                                                                      const char *name) {
    if (!strcmp(name, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (!strcmp(name, "vkCreateInstance")) return (PFN_vkVoidFunction)CreateInstance;
    if (!strcmp(name, "vkCreateDevice")) return (PFN_vkVoidFunction)CreateDevice;
    PFN_vkVoidFunction hook = device_hook(name);
    if (hook) return hook;
    return next_gipa ? next_gipa(instance, name) : NULL;
}
