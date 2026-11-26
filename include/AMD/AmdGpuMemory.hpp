#pragma once
#include "AmdGpuDevice.hpp"
#include <amdgpu.h>
#include <amdgpu_drm.h>

namespace GPU
{
    namespace Amd
    {
        enum BufferMapFlags
        {
            MapReadable = 1 << 0,
            MapWritable = 1 << 1,
            MapExecutable = 1 << 2,
        };

        enum BufferAccessFlags
        {
            None = 0,
            CpuAccessRequired = 1 << 0,
            CpuUncachedSpeculativeWriteCombining = 1 << 1,
            NoCpuAccess = 1 << 2,
            InitializeToZero = 1 << 3
        };

        enum class VirtualAddressRange
        {
            None,
            Low,
            High
        };

        enum class BufferDomain
        {
            Gtt,
            Vram,
            GttAndVram
        };

        class Buffer
        {
        public:
            void init()
            {
            }
            bool allocate(Device &device, uint64_t size, uint32_t alignment, BufferDomain domain, BufferAccessFlags accessFlags);
            bool destroy();

            uint64_t getSize() const
            {
                return size;
            }

            amdgpu_bo_handle getHandle() const
            {
                return bufferObjectHandle;
            }

            bool isValid() const
            {
                return bufferObjectHandle != nullptr;
            }

        private:
            Device *device = nullptr;
            amdgpu_bo_handle bufferObjectHandle = nullptr;

            uint64_t size = 0;
        };

        class VirtualMapping
        {
        public:
            bool bind(Device &device, Buffer& buffer, uint64_t size, uint64_t bufferOffset, uint32_t alignment,
                       uint64_t virtualAddress, BufferMapFlags mapFlags, VirtualAddressRange range);
            bool unbind();
            
            void *map();
            bool unmap();

            uint64_t getGpuAddress() const
            {
                return gpuAddress;
            }

            void *getCpuAddress() const
            {
                return cpuAddress;
            }

            uint64_t getSize() const
            {
                return size;
            }

        private:
            Buffer buffer;
            uint64_t bufferOffset = 0;
            amdgpu_va_handle virtualAddressRangeHandle = nullptr;
            uint64_t gpuAddress = 0;
            void *cpuAddress = nullptr;
            uint64_t size = 0;
        };
    }
}