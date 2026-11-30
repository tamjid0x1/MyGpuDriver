#pragma once
#ifndef TRVX_H
#define TRVX_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TRVX_API_VERSION_MAJOR 0
#define TRVX_API_VERSION_MINOR 1
#define TRVX_API_VERSION_PATCH 0

#define TRVX_MAKE_VERSION(major, minor, patch) \
    (((uint32_t)(major) << 22) | ((uint32_t)(minor) << 12) | ((uint32_t)(patch)))
#define TRVX_API_VERSION \
    TRVX_MAKE_VERSION(TRVX_API_VERSION_MAJOR, TRVX_API_VERSION_MINOR, TRVX_API_VERSION_PATCH)

#define TRVX_WHOLE_SIZE (~0ULL)
#define TRVX_TIMEOUT_INFINITE (~0ULL)

#define TRVX_MAX_PHYSICAL_DEVICE_NAME_SIZE 256
#define TRVX_MAX_DRIVER_NAME_SIZE 64

typedef enum TrvxResult
{
    TRVX_SUCCESS = 0,
    TRVX_NOT_READY = 1,
    TRVX_TIMEOUT = 2,
    TRVX_INCOMPLETE = 3,

    TRVX_ERROR_OUT_OF_HOST_MEMORY = -1,
    TRVX_ERROR_OUT_OF_DEVICE_MEMORY = -2,
    TRVX_ERROR_INITIALIZATION_FAILED = -3,
    TRVX_ERROR_DEVICE_LOST = -4,
    TRVX_ERROR_MEMORY_MAP_FAILED = -5,
    TRVX_ERROR_LAYER_NOT_PRESENT = -6,
    TRVX_ERROR_EXTENSION_NOT_PRESENT = -7,
    TRVX_ERROR_FEATURE_NOT_PRESENT = -8,
    TRVX_ERROR_INCOMPATIBLE_DRIVER = -9,
    TRVX_ERROR_TOO_MANY_OBJECTS = -10,
    TRVX_ERROR_FORMAT_NOT_SUPPORTED = -11,
    TRVX_ERROR_FRAGMENTED_POOL = -12,
    TRVX_ERROR_INVALID_POINTER = -13,
    TRVX_ERROR_UNKNOWN = -14,
    TRVX_ERROR_INVALID_QUEUE_FAMILY = -15,
} TrvxResult;

typedef enum TrvxQueueType
{
    TRVX_QUEUE_TYPE_UNIVERSAL = 0,
    TRVX_QUEUE_TYPE_COMPUTE = 1,
    TRVX_QUEUE_TYPE_DMA = 2,
} TrvxQueueType;

typedef enum TrvxQueueFlagBits
{
    TRVX_QUEUE_GRAPHICS_BIT = 1u << 0,
    TRVX_QUEUE_COMPUTE_BIT = 1u << 1,
    TRVX_QUEUE_TRANSFER_BIT = 1u << 2,
} TrvxQueueFlagBits;
typedef uint32_t TrvxQueueFlags;

typedef struct TrvxQueueFamilyProperties
{
    TrvxQueueType type;
    uint32_t queueCount;
    TrvxQueueFlags queueFlags;
} TrvxQueueFamilyProperties;

typedef struct TrvxDeviceQueueCreateInfo
{
    uint32_t queueFamilyIndex;
    uint32_t queueCount;
} TrvxDeviceQueueCreateInfo;

typedef enum TrvxSemaphoreType
{
    TRVX_SEMAPHORE_TYPE_BINARY = 0,
    TRVX_SEMAPHORE_TYPE_TIMELINE = 1,
} TrvxSemaphoreType;

typedef enum TrvxPhysicalDeviceType
{
    TRVX_PHYSICAL_DEVICE_TYPE_OTHER = 0,
    TRVX_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU = 1,
    TRVX_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU = 2,
    TRVX_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU = 3,
    TRVX_PHYSICAL_DEVICE_TYPE_CPU = 4,
} TrvxPhysicalDeviceType;

typedef enum TrvxBufferUsageFlagBits
{
    TRVX_BUFFER_USAGE_TRANSFER_SRC_BIT = 1u << 0,
    TRVX_BUFFER_USAGE_TRANSFER_DST_BIT = 1u << 1,
    TRVX_BUFFER_USAGE_STORAGE_BIT = 1u << 2,
    TRVX_BUFFER_USAGE_UNIFORM_BIT = 1u << 3,
} TrvxBufferUsageFlagBits;
typedef uint32_t TrvxBufferUsageFlags;

typedef enum TrvxMemoryPropertyFlagBits
{
    TRVX_MEMORY_PROPERTY_DEVICE_LOCAL_BIT = 1u << 0,
    TRVX_MEMORY_PROPERTY_HOST_VISIBLE_BIT = 1u << 1,
    TRVX_MEMORY_PROPERTY_HOST_COHERENT_BIT = 1u << 2,
} TrvxMemoryPropertyFlagBits;
typedef uint32_t TrvxMemoryPropertyFlags;

typedef struct TrvxInstance_T *TrvxInstance;
typedef struct TrvxPhysicalDevice_T *TrvxPhysicalDevice;
typedef struct TrvxDevice_T *TrvxDevice;
typedef struct TrvxQueue_T *TrvxQueue;
typedef struct TrvxBuffer_T *TrvxBuffer;
typedef struct TrvxFence_T *TrvxFence;
typedef struct TrvxCommandBuffer_T *TrvxCommandBuffer;
typedef struct TrvxSemaphore_T *TrvxSemaphore;

typedef struct TrvxApplicationInfo
{
    const char *applicationName;
    uint32_t applicationVersion;
    uint32_t apiVersion;
} TrvxApplicationInfo;

typedef struct TrvxInstanceCreateInfo
{
    const TrvxApplicationInfo *applicationInfo;
} TrvxInstanceCreateInfo;

typedef struct TrvxPhysicalDeviceProperties
{
    char deviceName[TRVX_MAX_PHYSICAL_DEVICE_NAME_SIZE];
    char driverName[TRVX_MAX_DRIVER_NAME_SIZE];
    uint32_t vendorID;
    uint32_t deviceID;
    TrvxPhysicalDeviceType deviceType;
    uint64_t videoMemoryBytes;
    uint32_t maxClockMegahertz;
    uint32_t apiVersion;
    uint32_t pciDomain;
    uint32_t pciBus;
    uint32_t pciDevice;
    uint32_t pciFunction;
} TrvxPhysicalDeviceProperties;

typedef struct TrvxDeviceCreateInfo
{
    uint32_t queueCreateInfoCount;
    const TrvxDeviceQueueCreateInfo *queueCreateInfos;
} TrvxDeviceCreateInfo;

typedef struct TrvxBufferCreateInfo
{
    uint64_t size;
    TrvxBufferUsageFlags usage;
    TrvxMemoryPropertyFlags memoryProperties;
} TrvxBufferCreateInfo;

typedef struct TrvxMemoryRequirements
{
    uint64_t size;
    uint64_t alignment;
    uint32_t memoryTypeBits;
} TrvxMemoryRequirements;

typedef struct TrvxSemaphoreCreateInfo
{
    TrvxSemaphoreType type;
    uint64_t initialValue;
} TrvxSemaphoreCreateInfo;

typedef struct TrvxSemaphoreSubmitInfo
{
    TrvxSemaphore semaphore;
    uint64_t value;
} TrvxSemaphoreSubmitInfo;

typedef struct TrvxSubmitInfo
{
    TrvxCommandBuffer commandBuffer;
    uint32_t waitSemaphoreCount;
    const TrvxSemaphoreSubmitInfo *waitSemaphores;
    uint32_t signalSemaphoreCount;
    const TrvxSemaphoreSubmitInfo *signalSemaphores;
} TrvxSubmitInfo;

/*
 * Generic function pointer used by the loader's name-based dispatch, mirroring
 * Vulkan's PFN_vkVoidFunction. Cast the result to the concrete command type.
 */
typedef void (*TrvxPFN_void_function)(void);

/*
 * Loader entry points. These are implemented by libtrvx and may dispatch into
 * any installed driver (shared library) discovered through ICD manifest files.
 */
TrvxResult trvxCreateInstance(const TrvxInstanceCreateInfo *createInfo, TrvxInstance *instance);
void trvxDestroyInstance(TrvxInstance instance);

TrvxResult trvxEnumeratePhysicalDevices(TrvxInstance instance, uint32_t *count, TrvxPhysicalDevice *physicalDevices);
void trvxGetPhysicalDeviceProperties(TrvxPhysicalDevice physicalDevice, TrvxPhysicalDeviceProperties *properties);

TrvxResult trvxGetPhysicalDeviceQueueFamilyProperties(TrvxPhysicalDevice physicalDevice, uint32_t *count,
                                                      TrvxQueueFamilyProperties *properties);

TrvxResult trvxCreateDevice(TrvxPhysicalDevice physicalDevice, const TrvxDeviceCreateInfo *createInfo, TrvxDevice *device);
void trvxDestroyDevice(TrvxDevice device);
TrvxResult trvxDeviceWaitIdle(TrvxDevice device);

TrvxResult trvxGetDeviceQueue(TrvxDevice device, uint32_t queueFamilyIndex, uint32_t queueIndex, TrvxQueue *queue);

TrvxResult trvxCreateBuffer(TrvxDevice device, const TrvxBufferCreateInfo *createInfo, TrvxBuffer *buffer);
void trvxDestroyBuffer(TrvxDevice device, TrvxBuffer buffer);
void trvxGetBufferMemoryRequirements(TrvxDevice device, TrvxBuffer buffer, TrvxMemoryRequirements *requirements);
TrvxResult trvxMapBuffer(TrvxDevice device, TrvxBuffer buffer, void **data);
TrvxResult trvxUnmapBuffer(TrvxDevice device, TrvxBuffer buffer);

TrvxResult trvxCreateCommandBuffer(TrvxDevice device, uint32_t queueFamilyIndex, TrvxCommandBuffer *commandBuffer);
void trvxDestroyCommandBuffer(TrvxDevice device, TrvxCommandBuffer commandBuffer);
TrvxResult trvxBeginCommandBuffer(TrvxCommandBuffer commandBuffer);
TrvxResult trvxEndCommandBuffer(TrvxCommandBuffer commandBuffer);
TrvxResult trvxCmdCopyBuffer(TrvxCommandBuffer commandBuffer, TrvxBuffer src, uint64_t srcOffset,
                             TrvxBuffer dst, uint64_t dstOffset, uint64_t size);
TrvxResult trvxCmdFillBuffer(TrvxCommandBuffer commandBuffer, TrvxBuffer dst, uint64_t offset,
                             uint64_t size, uint32_t value);

TrvxResult trvxCreateFence(TrvxDevice device, TrvxFence *fence);
void trvxDestroyFence(TrvxDevice device, TrvxFence fence);
TrvxResult trvxQueueSubmit(TrvxQueue queue, TrvxCommandBuffer commandBuffer, TrvxFence fence);
TrvxResult trvxWaitForFences(TrvxDevice device, uint32_t fenceCount, const TrvxFence *fences,
                             uint32_t waitAll, uint64_t timeout);
TrvxResult trvxResetFence(TrvxDevice device, TrvxFence fence);

TrvxResult trvxQueueSubmit2(TrvxQueue queue, const TrvxSubmitInfo *submitInfo, TrvxFence fence);

TrvxResult trvxCreateSemaphore(TrvxDevice device, const TrvxSemaphoreCreateInfo *createInfo, TrvxSemaphore *semaphore);
void trvxDestroySemaphore(TrvxDevice device, TrvxSemaphore semaphore);
TrvxResult trvxGetSemaphoreValue(TrvxDevice device, TrvxSemaphore semaphore, uint64_t *value);
TrvxResult trvxWaitSemaphores(TrvxDevice device, uint32_t semaphoreCount,
                              const TrvxSemaphoreSubmitInfo *semaphores, uint64_t timeout);
TrvxResult trvxSignalSemaphore(TrvxDevice device, TrvxSemaphore semaphore, uint64_t value);

/*
 * Name-based dispatch, like vkGetInstanceProcAddr / vkGetDeviceProcAddr.
 * Global commands resolve with a NULL instance; instance and device commands
 * require a non-NULL instance. Device commands additionally resolve through
 * trvxGetDeviceProcAddr with a non-NULL device. Unknown names return NULL.
 */
TrvxPFN_void_function trvxGetInstanceProcAddr(TrvxInstance instance, const char *pName);
TrvxPFN_void_function trvxGetDeviceProcAddr(TrvxDevice device, const char *pName);

#ifdef __cplusplus
}
#endif

#endif
