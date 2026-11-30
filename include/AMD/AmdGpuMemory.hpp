#pragma once
#include <cstdint>

namespace GPU
{
    namespace Amd
    {
        // Only a pointer/reference to Device is required here, so avoid the
        // Device -> AddressManager -> Image -> Memory include cycle.
        class Device;

        enum BufferMapFlags : uint32_t
        {
            MapReadable = 1 << 0,
            MapWritable = 1 << 1,
            MapExecutable = 1 << 2,
        };

        enum BufferAccessFlags : uint32_t
        {
            None = 0,
            CpuAccessRequired = 1 << 0,
            CpuUncachedSpeculativeWriteCombining = 1 << 1,
            NoCpuAccess = 1 << 2,
            InitializeToZero = 1 << 3
        };

        enum class MemoryType : uint32_t
        {
            Default,
            CacheCoherent,
            CacheNonCoherent,
            Uncached,
        };

        enum class VirtualAddressRange : uint32_t
        {
            None,
            Low,
            High
        };

        enum class BufferDomain : uint32_t
        {
            Gtt,
            Vram,
            GttAndVram
        };

        enum class SharedHandleType : uint32_t
        {
            Kms = 1,
            DmaBufFileDescriptor = 2
        };

        struct BufferObjectHandle
        {
            void *handle = nullptr;

            bool isValid() const
            {
                return handle != nullptr;
            }
        };

        struct VirtualAddressRangeHandle
        {
            void *handle = nullptr;

            bool isValid() const
            {
                return handle != nullptr;
            }
        };

        struct BufferMetadata
        {
            uint64_t flags = 0;
            uint64_t tilingInfo = 0;
            uint32_t data[64] = {};
        };

        struct BufferInfo
        {
            uint64_t allocationSizeBytes = 0;
            uint64_t physicalAlignmentBytes = 0;
            BufferDomain preferredDomain = BufferDomain::Gtt;
            uint32_t allocationFlags = 0;
            BufferMetadata metadata = {};
        };

        class Buffer
        {
        public:
            void init(Device *device)
            {
                this->device = device;
            }
            bool allocate(uint64_t size, uint32_t alignment, BufferDomain domain, BufferAccessFlags accessFlags);
            bool destroy();

            bool waitForIdle(uint64_t timeoutNanoseconds, bool &busy);
            bool queryInfo(BufferInfo &info);
            bool exportBuffer(SharedHandleType type, uint32_t &sharedHandle);
            bool importBuffer(SharedHandleType type, uint32_t sharedHandle);

            void *map();
            bool unmap();

            uint64_t getSize() const
            {
                return size;
            }

            BufferObjectHandle getHandle() const
            {
                return BufferObjectHandle{bufferObjectHandle};
            }

            Device *getDevice()
            {
                return device;
            }

            bool isValid() const
            {
                return bufferObjectHandle != nullptr;
            }

        private:
            Device *device = nullptr;
            void *bufferObjectHandle = nullptr;
            void *cpuAddress = nullptr;

            uint64_t size = 0;
        };

        namespace VirtualAddressSpace
        {
            bool allocateRange(Device &device, uint64_t size, uint32_t alignment,
                               uint64_t desiredVirtualAddress, VirtualAddressRange range,
                               uint64_t &allocatedVirtualAddress, VirtualAddressRangeHandle &virtualAddressRangeHandle);

            bool freeRange(VirtualAddressRangeHandle virtualAddressRangeHandle);

            bool map(Device &device, BufferObjectHandle bufferObjectHandle, uint64_t bufferOffset, uint64_t size,
                     uint64_t virtualAddress, BufferMapFlags mapFlags,
                     MemoryType memoryType = MemoryType::Default);

            bool unmap(Device &device, BufferObjectHandle bufferObjectHandle, uint64_t bufferOffset, uint64_t size,
                       uint64_t virtualAddress);

            bool reservePrt(Device &device, uint64_t size, uint64_t virtualAddress,
                            MemoryType memoryType = MemoryType::Default);

            bool replacePrt(Device &device, BufferObjectHandle bufferObjectHandle, uint64_t bufferOffset, uint64_t size,
                            uint64_t virtualAddress, BufferMapFlags mapFlags,
                            MemoryType memoryType = MemoryType::Default);

            bool discardPrt(Device &device, uint64_t size, uint64_t virtualAddress);
        }

        class SparseBuffer
        {
        public:
            bool init(Device &device, uint64_t size, MemoryType memoryType = MemoryType::Default);
            // Wait for GPU work using this VA range to finish before destroying it.
            bool destroy();

            // Keep the backing buffer alive until this range is unbound or rebound, and all
            // earlier GPU work using that binding has completed.
            bool bind(Buffer &backingBuffer, uint64_t backingOffset,
                      uint64_t sparseOffset, uint64_t size,
                      BufferMapFlags mapFlags = static_cast<BufferMapFlags>(
                          BufferMapFlags::MapReadable | BufferMapFlags::MapWritable));
            bool unbind(uint64_t sparseOffset, uint64_t size);
            bool isRangeCommitted(uint64_t sparseOffset, uint64_t size) const;

            uint64_t getGpuVirtualAddress() const { return gpuVirtualAddress; }
            uint64_t getSize() const { return size; }
            uint32_t getPageSize() const { return pageSize; }
            bool isInitialized() const { return device != nullptr; }

        private:
            bool validateRange(uint64_t offset, uint64_t size) const;

            Device *device = nullptr;
            VirtualAddressRangeHandle vaRange = {};
            uint8_t *committedPages = nullptr;
            uint64_t gpuVirtualAddress = 0;
            uint64_t size = 0;
            uint64_t pageCount = 0;
            uint32_t pageSize = 0;
            MemoryType memoryType = MemoryType::Default;
            bool prtReserved = false;
        };
    }
}
