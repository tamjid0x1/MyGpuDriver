#include "trvx/trvx_driver.h"

#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <xf86drm.h>

namespace
{
    constexpr uint32_t kNvidiaVendorId = 0x10DE;

    bool readPciInfo(const char *path, uint16_t &vendorId, uint16_t &deviceId,
                     uint32_t &domain, uint32_t &bus, uint32_t &device, uint32_t &function)
    {
        if (!path)
        {
            return false;
        }

        const int fd = open(path, O_RDONLY);
        if (fd < 0)
        {
            return false;
        }

        drmDevicePtr drmDevice = nullptr;
        bool ok = drmGetDevice(fd, &drmDevice) == 0 && drmDevice &&
                  drmDevice->bustype == DRM_BUS_PCI && drmDevice->deviceinfo.pci;

        if (ok)
        {
            const drmPciDeviceInfoPtr pci = drmDevice->deviceinfo.pci;
            vendorId = pci->vendor_id;
            deviceId = pci->device_id;
            if (drmDevice->businfo.pci)
            {
                domain = drmDevice->businfo.pci->domain;
                bus = drmDevice->businfo.pci->bus;
                device = drmDevice->businfo.pci->dev;
                function = drmDevice->businfo.pci->func;
            }
        }

        if (drmDevice)
        {
            drmFreeDevice(&drmDevice);
        }
        close(fd);
        return ok;
    }

    TrvxResult queryPhysicalDevice(const char *path, TrvxPhysicalDeviceProperties *outProperties)
    {
        if (!path || !outProperties)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        uint16_t vendorId = 0, deviceId = 0;
        uint32_t domain = 0, bus = 0, device = 0, function = 0;
        if (!readPciInfo(path, vendorId, deviceId, domain, bus, device, function))
        {
            return TRVX_ERROR_INCOMPATIBLE_DRIVER;
        }
        if (vendorId != kNvidiaVendorId)
        {
            return TRVX_ERROR_INCOMPATIBLE_DRIVER;
        }

        std::memset(outProperties, 0, sizeof(*outProperties));
        snprintf(outProperties->deviceName, sizeof(outProperties->deviceName),
                 "NVIDIA GPU (device 0x%04x) [stub]", deviceId);
        snprintf(outProperties->driverName, sizeof(outProperties->driverName), "trvx NVIDIA (stub)");
        outProperties->vendorID = vendorId;
        outProperties->deviceID = deviceId;
        outProperties->deviceType = TRVX_PHYSICAL_DEVICE_TYPE_OTHER;
        outProperties->apiVersion = TRVX_API_VERSION;
        outProperties->pciDomain = domain;
        outProperties->pciBus = bus;
        outProperties->pciDevice = device;
        outProperties->pciFunction = function;
        return TRVX_SUCCESS;
    }

    TrvxResult createDevice(const char *path, TrvxDriverDevice *outDevice)
    {
        (void)path;
        (void)outDevice;
        fprintf(stderr, "trvx: NVIDIA backend is a stub, device creation is not implemented\n");
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    void destroyDevice(TrvxDriverDevice device)
    {
        (void)device;
    }

    TrvxResult deviceWaitIdle(TrvxDriverDevice device)
    {
        (void)device;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult getQueue(TrvxDriverDevice device, TrvxQueueType type, uint32_t index, TrvxDriverQueue *outQueue)
    {
        (void)device;
        (void)type;
        (void)index;
        (void)outQueue;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult createBuffer(TrvxDriverDevice device, const TrvxBufferCreateInfo *createInfo,
                            TrvxDriverBuffer *outBuffer, TrvxMemoryRequirements *outRequirements)
    {
        (void)device;
        (void)createInfo;
        (void)outBuffer;
        (void)outRequirements;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    void destroyBuffer(TrvxDriverDevice device, TrvxDriverBuffer buffer)
    {
        (void)device;
        (void)buffer;
    }

    TrvxResult mapBuffer(TrvxDriverDevice device, TrvxDriverBuffer buffer, void **outData)
    {
        (void)device;
        (void)buffer;
        (void)outData;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult unmapBuffer(TrvxDriverDevice device, TrvxDriverBuffer buffer)
    {
        (void)device;
        (void)buffer;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    uint64_t getBufferGpuAddress(TrvxDriverBuffer buffer)
    {
        (void)buffer;
        return 0;
    }

    TrvxResult createCommandBuffer(TrvxDriverDevice device, TrvxQueueType type,
                                   TrvxDriverCommandBuffer *outCommandBuffer)
    {
        (void)device;
        (void)type;
        (void)outCommandBuffer;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    void destroyCommandBuffer(TrvxDriverDevice device, TrvxDriverCommandBuffer commandBuffer)
    {
        (void)device;
        (void)commandBuffer;
    }

    TrvxResult beginCommandBuffer(TrvxDriverCommandBuffer commandBuffer)
    {
        (void)commandBuffer;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult endCommandBuffer(TrvxDriverCommandBuffer commandBuffer)
    {
        (void)commandBuffer;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult cmdCopyBuffer(TrvxDriverCommandBuffer commandBuffer, TrvxDriverBuffer src, uint64_t srcOffset,
                             TrvxDriverBuffer dst, uint64_t dstOffset, uint64_t size)
    {
        (void)commandBuffer;
        (void)src;
        (void)srcOffset;
        (void)dst;
        (void)dstOffset;
        (void)size;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult cmdFillBuffer(TrvxDriverCommandBuffer commandBuffer, TrvxDriverBuffer dst, uint64_t offset,
                             uint64_t size, uint32_t value)
    {
        (void)commandBuffer;
        (void)dst;
        (void)offset;
        (void)size;
        (void)value;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult queueSubmit(TrvxDriverQueue queue, TrvxDriverCommandBuffer commandBuffer, uint64_t *outFenceValue)
    {
        (void)queue;
        (void)commandBuffer;
        (void)outFenceValue;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult waitFence(TrvxDriverQueue queue, uint64_t fenceValue, uint64_t timeout)
    {
        (void)queue;
        (void)fenceValue;
        (void)timeout;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult createSemaphore(TrvxDriverDevice device, const TrvxSemaphoreCreateInfo *createInfo,
                               TrvxDriverSemaphore *outSemaphore)
    {
        (void)device;
        (void)createInfo;
        (void)outSemaphore;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    void destroySemaphore(TrvxDriverDevice device, TrvxDriverSemaphore semaphore)
    {
        (void)device;
        (void)semaphore;
    }

    TrvxResult getSemaphoreValue(TrvxDriverDevice device, TrvxDriverSemaphore semaphore, uint64_t *value)
    {
        (void)device;
        (void)semaphore;
        (void)value;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult waitSemaphore(TrvxDriverDevice device, TrvxDriverSemaphore semaphore,
                             uint64_t value, uint64_t timeout)
    {
        (void)device;
        (void)semaphore;
        (void)value;
        (void)timeout;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult signalSemaphore(TrvxDriverDevice device, TrvxDriverSemaphore semaphore, uint64_t value)
    {
        (void)device;
        (void)semaphore;
        (void)value;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult queueSubmit2(TrvxDriverQueue queue, TrvxDriverCommandBuffer commandBuffer,
                            const TrvxDriverSemaphoreSubmitInfo *waits, uint32_t waitCount,
                            const TrvxDriverSemaphoreSubmitInfo *signals, uint32_t signalCount,
                            uint64_t *outFenceValue)
    {
        (void)queue;
        (void)commandBuffer;
        (void)waits;
        (void)waitCount;
        (void)signals;
        (void)signalCount;
        (void)outFenceValue;
        return TRVX_ERROR_FEATURE_NOT_PRESENT;
    }

    TrvxResult getQueueFamilyProperties(const char *path, uint32_t *count,
                                        TrvxQueueFamilyProperties *properties)
    {
        (void)path;
        (void)properties;
        if (!count)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        *count = 0;
        return TRVX_SUCCESS;
    }

    const TrvxDriverVtable g_vtable = {
        TRVX_DRIVER_INTERFACE_VERSION,
        TRVX_API_VERSION,
        "NVIDIA (stub)",
        kNvidiaVendorId,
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
        getQueueFamilyProperties,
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
