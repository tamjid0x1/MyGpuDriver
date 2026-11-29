#include "AMD/AmdGpuDevice.hpp"
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

namespace GPU::Amd
{
    bool Device::init(const char *devPath)
    {
        destroy();

        int fileDescriptor = open(devPath, O_RDWR);
        if (fileDescriptor < 0)
        {
            fprintf(stderr, "amd_gpu_device: failed to open %s\n", devPath);
            return false;
        }

        uint32_t major = 0;
        uint32_t minor = 0;
        amdgpu_device_handle handle = nullptr;
        if (amdgpu_device_initialize(fileDescriptor, &major, &minor, &handle))
        {
            fprintf(stderr, "amd_gpu_device: amdgpu_device_initialize failed\n");
            close(fileDescriptor);
            return false;
        }

        this->fileDescriptor = fileDescriptor;
        device = handle;
        drmMajorVersion = major;
        drmMinorVersion = minor;

        if (!info.query(fileDescriptor, device))
        {
            fprintf(stderr, "amd_gpu_device: failed to query gpu info\n");
            destroy();
            return false;
        }

        addressManager = AddressManager::create(info);
        if ((addressManager == nullptr) || !addressManager->init(info))
        {
            fprintf(stderr, "amd_gpu_device: addressManager->init failed\n");
            destroy();
            return false;
        }

        return true;
    }

    void Device::destroy()
    {
        if (addressManager != nullptr)
        {
            addressManager->destroy();
            delete addressManager;
            addressManager = nullptr;
        }
        if (device)
        {
            amdgpu_device_deinitialize(device);
            device = nullptr;
        }
        if (fileDescriptor >= 0)
        {
            close(fileDescriptor);
            fileDescriptor = -1;
        }
        drmMajorVersion = 0;
        drmMinorVersion = 0;
    }

    bool Device::readRegister(uint32_t regOffset, uint32_t *out)
    {
        if (!out)
            return false;

        if (amdgpu_read_mm_registers(device, regOffset / 4,
                                     1, 0xffffffff, 0, out) < 0)
        {
            return false;
        }

        return true;
    }

    uint64_t Device::vramUsage()
    {
        struct amdgpu_heap_info heap = {};
        amdgpu_query_heap_info(device, AMDGPU_GEM_DOMAIN_VRAM, 0, &heap);
        return heap.heap_usage;
    }

    uint64_t Device::gttUsage()
    {
        struct amdgpu_heap_info heap = {};
        amdgpu_query_heap_info(device, AMDGPU_GEM_DOMAIN_GTT, 0, &heap);
        return heap.heap_usage;
    }

    uint32_t Device::gpuTemperature()
    {
        uint32_t temp = 0;
        amdgpu_query_sensor_info(device, AMDGPU_INFO_SENSOR_GPU_TEMP, 4, &temp);
        return temp;
    }

    uint32_t Device::gpuClock()
    {
        uint32_t clock = 0;
        amdgpu_query_sensor_info(device, AMDGPU_INFO_SENSOR_GFX_SCLK, 4, &clock);
        return clock;
    }

    bool Device::checkGpuFault(uint64_t &faultAddress)
    {
        struct drm_amdgpu_info_gpuvm_fault fault = {};
        int r = amdgpu_query_info(device, AMDGPU_INFO_GPUVM_FAULT,
                                  sizeof(fault), &fault);
        if (r < 0 || !fault.status)
        {
            return false;
        }

        faultAddress = fault.addr;
        fprintf(stderr, "amd_gpu_device: GPU VM fault at 0x%llx status=0x%x\n",
                (unsigned long long)fault.addr, fault.status);
        return true;
    }
}