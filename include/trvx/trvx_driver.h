#pragma once
#ifndef TRVX_DRIVER_H
#define TRVX_DRIVER_H

#include "trvx/trvx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TRVX_DRIVER_INTERFACE_VERSION 3

/*
 * Driver-side handles. These are opaque to the loader; each driver defines the
 * concrete types behind them. The loader stores them inside its own public
 * handles and only ever passes them back to the owning driver.
 */
typedef void *TrvxDriverDevice;
typedef void *TrvxDriverQueue;
typedef void *TrvxDriverBuffer;
typedef void *TrvxDriverCommandBuffer;
typedef void *TrvxDriverSemaphore;

typedef struct TrvxDriverSemaphoreSubmitInfo
{
    TrvxDriverSemaphore semaphore;
    uint64_t value;
} TrvxDriverSemaphoreSubmitInfo;

/*
 * The driver interface. Every installed driver shared library exports exactly
 * one entry point, trvxGetDriverInterface(), which returns a pointer to one of
 * these immutable tables. Adding fields requires bumping
 * TRVX_DRIVER_INTERFACE_VERSION.
 */
typedef struct TrvxDriverVtable
{
    uint32_t structVersion;
    uint32_t apiVersion;
    const char *driverName;
    uint32_t vendorID;

    TrvxResult (*queryPhysicalDevice)(const char *path, TrvxPhysicalDeviceProperties *outProperties);

    TrvxResult (*createDevice)(const char *path, TrvxDriverDevice *outDevice);
    void (*destroyDevice)(TrvxDriverDevice device);
    TrvxResult (*deviceWaitIdle)(TrvxDriverDevice device);

    TrvxResult (*getQueue)(TrvxDriverDevice device, TrvxQueueType type, uint32_t index, TrvxDriverQueue *outQueue);

    TrvxResult (*createBuffer)(TrvxDriverDevice device, const TrvxBufferCreateInfo *createInfo,
                               TrvxDriverBuffer *outBuffer, TrvxMemoryRequirements *outRequirements);
    void (*destroyBuffer)(TrvxDriverDevice device, TrvxDriverBuffer buffer);
    TrvxResult (*mapBuffer)(TrvxDriverDevice device, TrvxDriverBuffer buffer, void **outData);
    TrvxResult (*unmapBuffer)(TrvxDriverDevice device, TrvxDriverBuffer buffer);
    uint64_t (*getBufferGpuAddress)(TrvxDriverBuffer buffer);

    TrvxResult (*createCommandBuffer)(TrvxDriverDevice device, TrvxQueueType type,
                                      TrvxDriverCommandBuffer *outCommandBuffer);
    void (*destroyCommandBuffer)(TrvxDriverDevice device, TrvxDriverCommandBuffer commandBuffer);
    TrvxResult (*beginCommandBuffer)(TrvxDriverCommandBuffer commandBuffer);
    TrvxResult (*endCommandBuffer)(TrvxDriverCommandBuffer commandBuffer);
    TrvxResult (*cmdCopyBuffer)(TrvxDriverCommandBuffer commandBuffer, TrvxDriverBuffer src, uint64_t srcOffset,
                                TrvxDriverBuffer dst, uint64_t dstOffset, uint64_t size);
    TrvxResult (*cmdFillBuffer)(TrvxDriverCommandBuffer commandBuffer, TrvxDriverBuffer dst, uint64_t offset,
                                uint64_t size, uint32_t value);

    TrvxResult (*queueSubmit)(TrvxDriverQueue queue, TrvxDriverCommandBuffer commandBuffer, uint64_t *outFenceValue);
    TrvxResult (*waitFence)(TrvxDriverQueue queue, uint64_t fenceValue, uint64_t timeout);

    TrvxResult (*createSemaphore)(TrvxDriverDevice device, const TrvxSemaphoreCreateInfo *createInfo,
                                  TrvxDriverSemaphore *outSemaphore);
    void (*destroySemaphore)(TrvxDriverDevice device, TrvxDriverSemaphore semaphore);
    TrvxResult (*getSemaphoreValue)(TrvxDriverDevice device, TrvxDriverSemaphore semaphore, uint64_t *value);
    TrvxResult (*waitSemaphore)(TrvxDriverDevice device, TrvxDriverSemaphore semaphore,
                                uint64_t value, uint64_t timeout);
    TrvxResult (*signalSemaphore)(TrvxDriverDevice device, TrvxDriverSemaphore semaphore, uint64_t value);
    TrvxResult (*queueSubmit2)(TrvxDriverQueue queue, TrvxDriverCommandBuffer commandBuffer,
                               const TrvxDriverSemaphoreSubmitInfo *waits, uint32_t waitCount,
                               const TrvxDriverSemaphoreSubmitInfo *signals, uint32_t signalCount,
                               uint64_t *outFenceValue);

    TrvxResult (*getQueueFamilyProperties)(const char *path, uint32_t *count,
                                           TrvxQueueFamilyProperties *properties);
} TrvxDriverVtable;

typedef const TrvxDriverVtable *(*TrvxGetDriverInterfaceFunc)(uint32_t requestedInterfaceVersion);

/*
 * Exported by every driver shared library. Returns NULL when the requested
 * interface version is unsupported.
 */
const TrvxDriverVtable *trvxGetDriverInterface(uint32_t requestedInterfaceVersion);

#ifdef __cplusplus
}
#endif

#endif
