#include "trvx/trvx_driver.h"

#include "AMD/AmdGpuDevice.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include "AMD/AmdGpuQueue.hpp"
#include "AMD/AmdGpuCommandBuffer.hpp"
#include "AMD/AmdGpuTimelineSemaphore.hpp"
#include "AMD/SDMA/SdmaCommandBuffer.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace
{
    struct AmdDriverQueue;

    struct AmdDriverDevice
    {
        GPU::Amd::Device device;
        std::vector<AmdDriverQueue *> queues;
    };

    struct AmdDriverQueue
    {
        GPU::Amd::Queue queue;
    };

    struct AmdDriverBuffer
    {
        GPU::Amd::Buffer buffer;
        GPU::Amd::VirtualAddressRangeHandle vaRange = {};
        uint64_t gpuAddress = 0;
        uint64_t size = 0;
        uint32_t alignment = 0;
        bool vaMapped = false;
        bool mapped = false;
    };

    struct AmdDriverCommandBuffer
    {
        GPU::Amd::CommandBuffer commandBuffer;
        GPU::Amd::Device *device = nullptr;
    };

    struct AmdDriverSemaphore
    {
        GPU::Amd::TimelineSemaphore semaphore;
        TrvxSemaphoreType type = TRVX_SEMAPHORE_TYPE_BINARY;
        uint64_t value = 0;
    };

    bool toAmdQueueType(TrvxQueueType type, GPU::Amd::QueueType &out)
    {
        switch (type)
        {
        case TRVX_QUEUE_TYPE_UNIVERSAL:
            out = GPU::Amd::QueueType::Universal;
            return true;
        case TRVX_QUEUE_TYPE_COMPUTE:
            out = GPU::Amd::QueueType::Compute;
            return true;
        case TRVX_QUEUE_TYPE_DMA:
            out = GPU::Amd::QueueType::Dma;
            return true;
        default:
            return false;
        }
    }

    const GPU::Amd::IpInfo *queueIpInfo(const GPU::Amd::Info &info, TrvxQueueType type)
    {
        switch (type)
        {
        case TRVX_QUEUE_TYPE_UNIVERSAL:
            return &info.graphicsIpInfo();
        case TRVX_QUEUE_TYPE_COMPUTE:
            return &info.computeIpInfo();
        case TRVX_QUEUE_TYPE_DMA:
            return &info.sdmaIpInfo();
        default:
            return nullptr;
        }
    }

    bool queueIndexToRingIndex(uint32_t availableRingMask, uint32_t queueIndex, uint32_t &ringIndex)
    {
        uint32_t seen = 0;
        for (uint32_t bit = 0; bit < 32; ++bit)
        {
            if ((availableRingMask & (1u << bit)) == 0)
            {
                continue;
            }
            if (seen == queueIndex)
            {
                ringIndex = bit;
                return true;
            }
            ++seen;
        }
        return false;
    }

    TrvxResult queryQueueFamilyProperties(const char *path, uint32_t *count,
                                          TrvxQueueFamilyProperties *outProperties)
    {
        if (!path || !count)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        GPU::Amd::Device device;
        if (!device.init(path))
        {
            return TRVX_ERROR_INCOMPATIBLE_DRIVER;
        }

        const GPU::Amd::Info &info = device.info;
        TrvxQueueFamilyProperties families[3] = {};
        uint32_t familyCount = 0;

        const GPU::Amd::IpInfo *gfx = &info.graphicsIpInfo();
        if (gfx->supported && gfx->availableRingCount > 0)
        {
            families[familyCount++] = TrvxQueueFamilyProperties{
                TRVX_QUEUE_TYPE_UNIVERSAL,
                gfx->availableRingCount,
                TRVX_QUEUE_GRAPHICS_BIT | TRVX_QUEUE_COMPUTE_BIT | TRVX_QUEUE_TRANSFER_BIT};
        }

        const GPU::Amd::IpInfo *compute = &info.computeIpInfo();
        if (compute->supported && compute->availableRingCount > 0)
        {
            families[familyCount++] = TrvxQueueFamilyProperties{
                TRVX_QUEUE_TYPE_COMPUTE,
                compute->availableRingCount,
                TRVX_QUEUE_COMPUTE_BIT | TRVX_QUEUE_TRANSFER_BIT};
        }

        const GPU::Amd::IpInfo *dma = &info.sdmaIpInfo();
        if (dma->supported && dma->availableRingCount > 0)
        {
            families[familyCount++] = TrvxQueueFamilyProperties{
                TRVX_QUEUE_TYPE_DMA,
                dma->availableRingCount,
                TRVX_QUEUE_TRANSFER_BIT};
        }

        device.destroy();

        if (!outProperties)
        {
            *count = familyCount;
            return TRVX_SUCCESS;
        }

        const uint32_t copyCount = std::min(*count, familyCount);
        for (uint32_t i = 0; i < copyCount; ++i)
        {
            outProperties[i] = families[i];
        }
        *count = copyCount;
        return TRVX_SUCCESS;
    }

    TrvxResult queryPhysicalDevice(const char *path, TrvxPhysicalDeviceProperties *outProperties)
    {
        if (!path || !outProperties)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        GPU::Amd::Device device;
        if (!device.init(path))
        {
            return TRVX_ERROR_INCOMPATIBLE_DRIVER;
        }

        std::memset(outProperties, 0, sizeof(*outProperties));

        const GPU::Amd::Info &info = device.info;
        snprintf(outProperties->deviceName, sizeof(outProperties->deviceName), "%s",
                 info.name ? info.name : "AMD GPU");
        snprintf(outProperties->driverName, sizeof(outProperties->driverName), "trvx AMD (amdgpu)");

        outProperties->vendorID = 0x1002;
        outProperties->deviceID = info.pciDeviceId;
        outProperties->deviceType = info.isIntegrated()
                                        ? TRVX_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU
                                        : TRVX_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
        outProperties->videoMemoryBytes = info.vramSizeKb * 1024ULL;
        outProperties->maxClockMegahertz = info.maxGpuFreqMhz;
        outProperties->apiVersion = TRVX_API_VERSION;

        device.destroy();
        return TRVX_SUCCESS;
    }

    TrvxResult createDevice(const char *path, TrvxDriverDevice *outDevice)
    {
        if (!path || !outDevice)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *driverDevice = new (std::nothrow) AmdDriverDevice();
        if (!driverDevice)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        if (!driverDevice->device.init(path))
        {
            delete driverDevice;
            return TRVX_ERROR_INITIALIZATION_FAILED;
        }

        *outDevice = driverDevice;
        return TRVX_SUCCESS;
    }

    void destroyDevice(TrvxDriverDevice handle)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        if (!driverDevice)
        {
            return;
        }

        for (AmdDriverQueue *queue : driverDevice->queues)
        {
            queue->queue.destroy();
            delete queue;
        }
        driverDevice->queues.clear();
        driverDevice->device.destroy();
        delete driverDevice;
    }

    TrvxResult deviceWaitIdle(TrvxDriverDevice handle)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        if (!driverDevice)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        constexpr uint64_t timeoutNs = 5ULL * 1000ULL * 1000ULL * 1000ULL;
        bool ok = true;
        for (AmdDriverQueue *queue : driverDevice->queues)
        {
            if (!queue->queue.waitIdle(timeoutNs))
            {
                ok = false;
            }
        }
        return ok ? TRVX_SUCCESS : TRVX_TIMEOUT;
    }

    TrvxResult getQueue(TrvxDriverDevice handle, TrvxQueueType type, uint32_t index, TrvxDriverQueue *outQueue)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        if (!driverDevice || !outQueue)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        GPU::Amd::QueueType amdType;
        if (!toAmdQueueType(type, amdType))
        {
            return TRVX_ERROR_FEATURE_NOT_PRESENT;
        }

        const GPU::Amd::IpInfo *ipInfo = queueIpInfo(driverDevice->device.info, type);
        if (!ipInfo || !ipInfo->supported)
        {
            return TRVX_ERROR_FEATURE_NOT_PRESENT;
        }

        uint32_t ringIndex = 0;
        if (!queueIndexToRingIndex(ipInfo->availableRingMask, index, ringIndex))
        {
            return TRVX_ERROR_INVALID_QUEUE_FAMILY;
        }

        auto *driverQueue = new (std::nothrow) AmdDriverQueue();
        if (!driverQueue)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        if (!driverQueue->queue.init(driverDevice->device, amdType,
                                     GPU::Amd::QueuePriority::Normal, ringIndex))
        {
            delete driverQueue;
            return TRVX_ERROR_INITIALIZATION_FAILED;
        }

        driverDevice->queues.push_back(driverQueue);
        *outQueue = driverQueue;
        return TRVX_SUCCESS;
    }

    TrvxResult createBuffer(TrvxDriverDevice handle, const TrvxBufferCreateInfo *createInfo,
                            TrvxDriverBuffer *outBuffer, TrvxMemoryRequirements *outRequirements)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        if (!driverDevice || !createInfo || !outBuffer || createInfo->size == 0)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *driverBuffer = new (std::nothrow) AmdDriverBuffer();
        if (!driverBuffer)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        constexpr uint32_t alignment = 4096;
        driverBuffer->size = createInfo->size;
        driverBuffer->alignment = alignment;

        GPU::Amd::BufferAccessFlags accessFlags = GPU::Amd::BufferAccessFlags::None;
        if (createInfo->memoryProperties & TRVX_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
        {
            accessFlags = static_cast<GPU::Amd::BufferAccessFlags>(
                GPU::Amd::BufferAccessFlags::CpuAccessRequired |
                GPU::Amd::BufferAccessFlags::CpuUncachedSpeculativeWriteCombining);
        }

        driverBuffer->buffer.init(&driverDevice->device);
        if (!driverBuffer->buffer.allocate(createInfo->size, alignment,
                                           GPU::Amd::BufferDomain::Gtt, accessFlags))
        {
            delete driverBuffer;
            return TRVX_ERROR_OUT_OF_DEVICE_MEMORY;
        }

        if (!GPU::Amd::VirtualAddressSpace::allocateRange(
                driverDevice->device, createInfo->size, alignment, 0,
                GPU::Amd::VirtualAddressRange::None,
                driverBuffer->gpuAddress, driverBuffer->vaRange))
        {
            driverBuffer->buffer.destroy();
            delete driverBuffer;
            return TRVX_ERROR_OUT_OF_DEVICE_MEMORY;
        }

        const auto mapFlags = static_cast<GPU::Amd::BufferMapFlags>(
            GPU::Amd::BufferMapFlags::MapReadable | GPU::Amd::BufferMapFlags::MapWritable);
        if (!GPU::Amd::VirtualAddressSpace::map(
                driverDevice->device, driverBuffer->buffer.getHandle(), 0, createInfo->size,
                driverBuffer->gpuAddress, mapFlags))
        {
            GPU::Amd::VirtualAddressSpace::freeRange(driverBuffer->vaRange);
            driverBuffer->buffer.destroy();
            delete driverBuffer;
            return TRVX_ERROR_OUT_OF_DEVICE_MEMORY;
        }
        driverBuffer->vaMapped = true;

        if (outRequirements)
        {
            outRequirements->size = createInfo->size;
            outRequirements->alignment = alignment;
            outRequirements->memoryTypeBits = 0x1;
        }

        *outBuffer = driverBuffer;
        return TRVX_SUCCESS;
    }

    void destroyBuffer(TrvxDriverDevice handle, TrvxDriverBuffer bufferHandle)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        auto *driverBuffer = static_cast<AmdDriverBuffer *>(bufferHandle);
        if (!driverDevice || !driverBuffer)
        {
            return;
        }

        if (driverBuffer->mapped)
        {
            driverBuffer->buffer.unmap();
            driverBuffer->mapped = false;
        }
        if (driverBuffer->vaMapped)
        {
            GPU::Amd::VirtualAddressSpace::unmap(
                driverDevice->device, driverBuffer->buffer.getHandle(),
                0, driverBuffer->size, driverBuffer->gpuAddress);
            driverBuffer->vaMapped = false;
        }
        if (driverBuffer->vaRange.isValid())
        {
            GPU::Amd::VirtualAddressSpace::freeRange(driverBuffer->vaRange);
        }
        driverBuffer->buffer.destroy();
        delete driverBuffer;
    }

    TrvxResult mapBuffer(TrvxDriverDevice handle, TrvxDriverBuffer bufferHandle, void **outData)
    {
        (void)handle;
        auto *driverBuffer = static_cast<AmdDriverBuffer *>(bufferHandle);
        if (!driverBuffer || !outData)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        void *cpuAddress = driverBuffer->buffer.map();
        if (!cpuAddress)
        {
            return TRVX_ERROR_MEMORY_MAP_FAILED;
        }
        driverBuffer->mapped = true;
        *outData = cpuAddress;
        return TRVX_SUCCESS;
    }

    TrvxResult unmapBuffer(TrvxDriverDevice handle, TrvxDriverBuffer bufferHandle)
    {
        (void)handle;
        auto *driverBuffer = static_cast<AmdDriverBuffer *>(bufferHandle);
        if (!driverBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        if (driverBuffer->mapped)
        {
            driverBuffer->buffer.unmap();
            driverBuffer->mapped = false;
        }
        return TRVX_SUCCESS;
    }

    uint64_t getBufferGpuAddress(TrvxDriverBuffer bufferHandle)
    {
        auto *driverBuffer = static_cast<AmdDriverBuffer *>(bufferHandle);
        return driverBuffer ? driverBuffer->gpuAddress : 0;
    }

    TrvxResult createCommandBuffer(TrvxDriverDevice handle, TrvxQueueType type,
                                   TrvxDriverCommandBuffer *outCommandBuffer)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        if (!driverDevice || !outCommandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        GPU::Amd::QueueType amdType;
        if (!toAmdQueueType(type, amdType))
        {
            return TRVX_ERROR_FEATURE_NOT_PRESENT;
        }

        auto *driverCommandBuffer = new (std::nothrow) AmdDriverCommandBuffer();
        if (!driverCommandBuffer)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        driverCommandBuffer->device = &driverDevice->device;

        if (!driverCommandBuffer->commandBuffer.init(driverDevice->device, amdType))
        {
            delete driverCommandBuffer;
            return TRVX_ERROR_INITIALIZATION_FAILED;
        }

        *outCommandBuffer = driverCommandBuffer;
        return TRVX_SUCCESS;
    }

    void destroyCommandBuffer(TrvxDriverDevice handle, TrvxDriverCommandBuffer commandBufferHandle)
    {
        (void)handle;
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        if (!driverCommandBuffer)
        {
            return;
        }
        driverCommandBuffer->commandBuffer.destroy();
        delete driverCommandBuffer;
    }

    TrvxResult beginCommandBuffer(TrvxDriverCommandBuffer commandBufferHandle)
    {
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        if (!driverCommandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return driverCommandBuffer->commandBuffer.begin() ? TRVX_SUCCESS : TRVX_ERROR_UNKNOWN;
    }

    TrvxResult endCommandBuffer(TrvxDriverCommandBuffer commandBufferHandle)
    {
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        if (!driverCommandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return driverCommandBuffer->commandBuffer.end() ? TRVX_SUCCESS : TRVX_ERROR_UNKNOWN;
    }

    TrvxResult cmdCopyBuffer(TrvxDriverCommandBuffer commandBufferHandle, TrvxDriverBuffer srcHandle,
                             uint64_t srcOffset, TrvxDriverBuffer dstHandle, uint64_t dstOffset, uint64_t size)
    {
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        auto *src = static_cast<AmdDriverBuffer *>(srcHandle);
        auto *dst = static_cast<AmdDriverBuffer *>(dstHandle);
        if (!driverCommandBuffer || !src || !dst)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if (size == 0)
        {
            return TRVX_SUCCESS;
        }
        if (size > src->size || srcOffset > (src->size - size) ||
            size > dst->size || dstOffset > (dst->size - size))
        {
            return TRVX_ERROR_UNKNOWN;
        }

        if (!driverCommandBuffer->commandBuffer.addReferencedBuffer(&src->buffer) ||
            !driverCommandBuffer->commandBuffer.addReferencedBuffer(&dst->buffer))
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        if (!GPU::Amd::Sdma::CopyMemory(*driverCommandBuffer->device,
                                        driverCommandBuffer->commandBuffer,
                                        src->gpuAddress + srcOffset,
                                        dst->gpuAddress + dstOffset, size))
        {
            return TRVX_ERROR_FEATURE_NOT_PRESENT;
        }
        return TRVX_SUCCESS;
    }

    TrvxResult cmdFillBuffer(TrvxDriverCommandBuffer commandBufferHandle, TrvxDriverBuffer dstHandle,
                             uint64_t offset, uint64_t size, uint32_t value)
    {
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        auto *dst = static_cast<AmdDriverBuffer *>(dstHandle);
        if (!driverCommandBuffer || !dst)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if (size == 0)
        {
            return TRVX_SUCCESS;
        }
        if (size > dst->size || offset > (dst->size - size))
        {
            return TRVX_ERROR_UNKNOWN;
        }

        if (!driverCommandBuffer->commandBuffer.addReferencedBuffer(&dst->buffer))
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        if (!GPU::Amd::Sdma::FillMemory(*driverCommandBuffer->device,
                                        driverCommandBuffer->commandBuffer,
                                        dst->gpuAddress + offset, size, value))
        {
            return TRVX_ERROR_FEATURE_NOT_PRESENT;
        }
        return TRVX_SUCCESS;
    }

    TrvxResult queueSubmit(TrvxDriverQueue queueHandle, TrvxDriverCommandBuffer commandBufferHandle,
                           uint64_t *outFenceValue)
    {
        auto *driverQueue = static_cast<AmdDriverQueue *>(queueHandle);
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        if (!driverQueue || !driverCommandBuffer || !outFenceValue)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        uint64_t fenceValue = 0;
        if (!driverQueue->queue.submit(driverCommandBuffer->commandBuffer, fenceValue))
        {
            return TRVX_ERROR_UNKNOWN;
        }
        *outFenceValue = fenceValue;
        return TRVX_SUCCESS;
    }

    TrvxResult waitFence(TrvxDriverQueue queueHandle, uint64_t fenceValue, uint64_t timeout)
    {
        auto *driverQueue = static_cast<AmdDriverQueue *>(queueHandle);
        if (!driverQueue)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return driverQueue->queue.waitFence(fenceValue, timeout) ? TRVX_SUCCESS : TRVX_TIMEOUT;
    }

    TrvxResult createSemaphore(TrvxDriverDevice handle, const TrvxSemaphoreCreateInfo *createInfo,
                               TrvxDriverSemaphore *outSemaphore)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        if (!driverDevice || !createInfo || !outSemaphore)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *semaphore = new (std::nothrow) AmdDriverSemaphore();
        if (!semaphore)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        semaphore->type = createInfo->type;
        semaphore->value = (createInfo->type == TRVX_SEMAPHORE_TYPE_TIMELINE)
                               ? createInfo->initialValue
                               : 0;

        if (!semaphore->semaphore.init(driverDevice->device, semaphore->value))
        {
            delete semaphore;
            return TRVX_ERROR_FEATURE_NOT_PRESENT;
        }

        *outSemaphore = semaphore;
        return TRVX_SUCCESS;
    }

    void destroySemaphore(TrvxDriverDevice handle, TrvxDriverSemaphore semaphoreHandle)
    {
        (void)handle;
        auto *semaphore = static_cast<AmdDriverSemaphore *>(semaphoreHandle);
        if (!semaphore)
        {
            return;
        }
        semaphore->semaphore.destroy();
        delete semaphore;
    }

    TrvxResult getSemaphoreValue(TrvxDriverDevice handle, TrvxDriverSemaphore semaphoreHandle,
                                 uint64_t *value)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        auto *semaphore = static_cast<AmdDriverSemaphore *>(semaphoreHandle);
        if (!driverDevice || !semaphore || !value)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        if (semaphore->type == TRVX_SEMAPHORE_TYPE_BINARY)
        {
            *value = semaphore->value;
            return TRVX_SUCCESS;
        }

        uint64_t current = 0;
        if (!semaphore->semaphore.getValue(current))
        {
            return TRVX_ERROR_UNKNOWN;
        }
        *value = current;
        return TRVX_SUCCESS;
    }

    TrvxResult waitSemaphore(TrvxDriverDevice handle, TrvxDriverSemaphore semaphoreHandle,
                             uint64_t value, uint64_t timeout)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        auto *semaphore = static_cast<AmdDriverSemaphore *>(semaphoreHandle);
        if (!driverDevice || !semaphore)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        const uint64_t target = (semaphore->type == TRVX_SEMAPHORE_TYPE_BINARY)
                                    ? semaphore->value
                                    : value;

        constexpr uint64_t maxTimeoutNanoseconds = 0x7fffffffffffffffULL;
        const uint64_t timeoutNanoseconds = (timeout > maxTimeoutNanoseconds)
                                                ? maxTimeoutNanoseconds
                                                : timeout;
        return semaphore->semaphore.wait(target, timeoutNanoseconds) ? TRVX_SUCCESS : TRVX_TIMEOUT;
    }

    TrvxResult signalSemaphore(TrvxDriverDevice handle, TrvxDriverSemaphore semaphoreHandle,
                               uint64_t value)
    {
        auto *driverDevice = static_cast<AmdDriverDevice *>(handle);
        auto *semaphore = static_cast<AmdDriverSemaphore *>(semaphoreHandle);
        if (!driverDevice || !semaphore)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        uint64_t target = value;
        if (semaphore->type == TRVX_SEMAPHORE_TYPE_BINARY)
        {
            target = ++semaphore->value;
        }
        else
        {
            semaphore->value = value;
        }

        return semaphore->semaphore.signal(target) ? TRVX_SUCCESS : TRVX_ERROR_UNKNOWN;
    }

    TrvxResult queueSubmit2(TrvxDriverQueue queueHandle, TrvxDriverCommandBuffer commandBufferHandle,
                            const TrvxDriverSemaphoreSubmitInfo *waits, uint32_t waitCount,
                            const TrvxDriverSemaphoreSubmitInfo *signals, uint32_t signalCount,
                            uint64_t *outFenceValue)
    {
        auto *driverQueue = static_cast<AmdDriverQueue *>(queueHandle);
        auto *driverCommandBuffer = static_cast<AmdDriverCommandBuffer *>(commandBufferHandle);
        if (!driverQueue || !driverCommandBuffer || !outFenceValue)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if ((waitCount > 0 && !waits) || (signalCount > 0 && !signals))
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        std::vector<GPU::Amd::TimelineSemaphorePoint> waitPoints;
        waitPoints.reserve(waitCount);
        for (uint32_t i = 0; i < waitCount; ++i)
        {
            auto *semaphore = static_cast<AmdDriverSemaphore *>(waits[i].semaphore);
            if (!semaphore)
            {
                return TRVX_ERROR_INVALID_POINTER;
            }
            const uint64_t value = (semaphore->type == TRVX_SEMAPHORE_TYPE_BINARY)
                                       ? semaphore->value
                                       : waits[i].value;
            waitPoints.push_back({&semaphore->semaphore, value});
        }

        std::vector<GPU::Amd::TimelineSemaphorePoint> signalPoints;
        signalPoints.reserve(signalCount);
        for (uint32_t i = 0; i < signalCount; ++i)
        {
            auto *semaphore = static_cast<AmdDriverSemaphore *>(signals[i].semaphore);
            if (!semaphore)
            {
                return TRVX_ERROR_INVALID_POINTER;
            }
            uint64_t value = signals[i].value;
            if (semaphore->type == TRVX_SEMAPHORE_TYPE_BINARY)
            {
                value = ++semaphore->value;
            }
            else
            {
                semaphore->value = value;
            }
            signalPoints.push_back({&semaphore->semaphore, value});
        }

        uint64_t fenceValue = 0;
        if (!driverQueue->queue.submit(
                driverCommandBuffer->commandBuffer,
                waitPoints.empty() ? nullptr : waitPoints.data(), static_cast<uint32_t>(waitPoints.size()),
                signalPoints.empty() ? nullptr : signalPoints.data(), static_cast<uint32_t>(signalPoints.size()),
                fenceValue))
        {
            return TRVX_ERROR_UNKNOWN;
        }
        *outFenceValue = fenceValue;
        return TRVX_SUCCESS;
    }

    const TrvxDriverVtable g_vtable = {
        TRVX_DRIVER_INTERFACE_VERSION,
        TRVX_API_VERSION,
        "AMD (amdgpu)",
        0x1002,
        queryPhysicalDevice,
        createDevice,
        destroyDevice,
        deviceWaitIdle,
        getQueue,
        createBuffer,
        destroyBuffer,
        mapBuffer,
        unmapBuffer,
        getBufferGpuAddress,
        createCommandBuffer,
        destroyCommandBuffer,
        beginCommandBuffer,
        endCommandBuffer,
        cmdCopyBuffer,
        cmdFillBuffer,
        queueSubmit,
        waitFence,
        createSemaphore,
        destroySemaphore,
        getSemaphoreValue,
        waitSemaphore,
        signalSemaphore,
        queueSubmit2,
        queryQueueFamilyProperties,
    };
}

extern "C" const TrvxDriverVtable *trvxGetDriverInterface(uint32_t requestedInterfaceVersion)
{
    if (requestedInterfaceVersion != TRVX_DRIVER_INTERFACE_VERSION)
    {
        return nullptr;
    }
    return &g_vtable;
}
