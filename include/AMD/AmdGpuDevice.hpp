#pragma once

#include <cstdint>
#include <amdgpu.h>
#include <amdgpu_drm.h>
#include "AMD/AmdGpuInfo.hpp"
#include "AMD/AmdGpuAddressManager.hpp"

namespace GPU
{
    namespace Amd
    {
        class Device
        {
        public:
            Info                     info;
            AddressManager *addressManager = nullptr;

            bool init(const char *devPath = "/dev/dri/renderD128");
            void destroy();

            bool readRegister(uint32_t regOffset, uint32_t *out);
            uint64_t vramUsage();
            uint64_t gttUsage();
            uint32_t gpuTemperature();
            uint32_t gpuClock();
            bool checkGpuFault(uint64_t& faultAddress);

            amdgpu_device_handle getDevice() const { return device; }
            int getFileDescriptor() const { return fileDescriptor; }
            uint32_t getDrmMajorVersion() const { return drmMajorVersion; }
            uint32_t getDrmMinorVersion() const { return drmMinorVersion; }

        private:
            int fileDescriptor = -1;
            amdgpu_device_handle device = nullptr;
            uint32_t drmMajorVersion = 0;
            uint32_t drmMinorVersion = 0;
        };
    }
}