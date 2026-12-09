/* VK_LAYER_ORDER1886_fault: a pass-through Vulkan layer for controlled device-loss tests (Pkg-1A).
 *
 * Every call goes to the next layer or the driver unchanged, until the file named by
 * ORDER1886_FAULT_TRIGGER exists. From then on the selected entry points return
 * VK_ERROR_DEVICE_LOST without calling the driver. ORDER1886_FAULT_FUNCS picks them, comma
 * separated: wait (vkWaitSemaphores and its KHR alias, the default), acquire
 * (vkAcquireNextImageKHR), present (vkQueuePresentKHR).
 * Implicit layers load above this explicit one. If one of them implements acquire or present
 * itself (gamescope's WSI layer resolves vkAcquireNextImageKHR; a frame-generation layer may own
 * vkQueuePresentKHR), the call never reaches this layer: set VK_LOADER_LAYERS_DISABLE=~implicit~
 * for acquire/present runs (check with vkGetDeviceProcAddr which library answers). That is which is what the application sees on a real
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
static PFN_vkAcquireNextImageKHR next_acquire;
static PFN_vkQueuePresentKHR next_present;
static atomic_ulong injected;

static int selected(const char *func) {
    const char *list = getenv("ORDER1886_FAULT_FUNCS");
    if (!list || !*list) list = "wait";
    const size_t n = strlen(func);
    for (const char *p = list; *p;) {
        const char *end = strchr(p, ',');
        const size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len == n && !strncmp(p, func, n)) return 1;
        if (!end) break;
        p = end + 1;
    }
    return 0;
}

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
    if (selected("wait") && armed()) return inject("vkWaitSemaphores");
    return next_wait(device, info, timeout);
}

static VKAPI_ATTR VkResult VKAPI_CALL WaitSemaphoresKHR(VkDevice device,
                                                        const VkSemaphoreWaitInfo *info,
                                                        uint64_t timeout) {
    if (selected("wait") && armed()) return inject("vkWaitSemaphoresKHR");
    return next_wait_khr(device, info, timeout);
}

static VKAPI_ATTR VkResult VKAPI_CALL AcquireNextImageKHR(VkDevice device, VkSwapchainKHR swapchain,
                                                          uint64_t timeout, VkSemaphore semaphore,
                                                          VkFence fence, uint32_t *index) {
    if (selected("acquire") && armed()) return inject("vkAcquireNextImageKHR");
    return next_acquire(device, swapchain, timeout, semaphore, fence, index);
}

static VKAPI_ATTR VkResult VKAPI_CALL QueuePresentKHR(VkQueue queue, const VkPresentInfoKHR *info) {
    if (selected("present") && armed()) return inject("vkQueuePresentKHR");
    return next_present(queue, info);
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
        next_acquire = (PFN_vkAcquireNextImageKHR)next_gdpa(*device, "vkAcquireNextImageKHR");
        next_present = (PFN_vkQueuePresentKHR)next_gdpa(*device, "vkQueuePresentKHR");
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
    if (!strcmp(name, "vkAcquireNextImageKHR"))
        return next_acquire ? (PFN_vkVoidFunction)AcquireNextImageKHR : NULL;
    if (!strcmp(name, "vkQueuePresentKHR"))
        return next_present ? (PFN_vkVoidFunction)QueuePresentKHR : NULL;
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
