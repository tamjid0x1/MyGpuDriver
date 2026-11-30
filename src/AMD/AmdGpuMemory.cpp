#include "AMD/AmdGpuMemory.hpp"
#include "AMD/AmdGpuDevice.hpp"
#include <amdgpu.h>
#include <amdgpu_drm.h>
#include <cstdlib>
#include <cstring>

namespace GPU::Amd
{
    static inline uint64_t convertMemoryType(MemoryType memoryType)
    {
        switch (memoryType)
        {
        case MemoryType::Default:
            return AMDGPU_VM_MTYPE_DEFAULT;
        case MemoryType::CacheCoherent:
            return AMDGPU_VM_MTYPE_CC;
        case MemoryType::CacheNonCoherent:
            return AMDGPU_VM_MTYPE_NC;
        case MemoryType::Uncached:
            return AMDGPU_VM_MTYPE_UC;
        default:
            return AMDGPU_VM_MTYPE_DEFAULT;
        }
    }

    static inline uint64_t convertVirtualAddressFlags(BufferMapFlags mapFlags)
    {
        uint64_t virtualAddressFlags = 0;
        if (mapFlags & BufferMapFlags::MapReadable)
        {
            virtualAddressFlags |= AMDGPU_VM_PAGE_READABLE;
        }
        if (mapFlags & BufferMapFlags::MapWritable)
        {
            virtualAddressFlags |= AMDGPU_VM_PAGE_WRITEABLE;
        }
        if (mapFlags & BufferMapFlags::MapExecutable)
        {
            virtualAddressFlags |= AMDGPU_VM_PAGE_EXECUTABLE;
        }
        return virtualAddressFlags;
    }

    static inline uint32_t convertVirtualAddressRange(VirtualAddressRange range)
    {
        switch (range)
        {
        case VirtualAddressRange::Low:
            return AMDGPU_VA_RANGE_32_BIT;
        case VirtualAddressRange::High:
            return AMDGPU_VA_RANGE_HIGH;
        case VirtualAddressRange::None:
            return 0;
        default:
            return 0;
        }
    }

    static inline uint32_t convertDomain(BufferDomain domain)
    {
        switch (domain)
        {
        case BufferDomain::Gtt:
            return AMDGPU_GEM_DOMAIN_GTT;
        case BufferDomain::Vram:
            return AMDGPU_GEM_DOMAIN_VRAM;
        case BufferDomain::GttAndVram:
            return AMDGPU_GEM_DOMAIN_GTT | AMDGPU_GEM_DOMAIN_VRAM;
        default:
            return AMDGPU_GEM_DOMAIN_GTT;
        }
    }

    static inline BufferDomain convertDomainFromAmdgpu(uint32_t domain)
    {
        if ((domain & AMDGPU_GEM_DOMAIN_GTT) && (domain & AMDGPU_GEM_DOMAIN_VRAM))
        {
            return BufferDomain::GttAndVram;
        }
        if (domain & AMDGPU_GEM_DOMAIN_VRAM)
        {
            return BufferDomain::Vram;
        }
        return BufferDomain::Gtt;
    }

    static inline uint32_t convertBufferAccess(BufferAccessFlags accessFlags, BufferDomain domain)
    {
        uint32_t bufferAccessflags = 0;
        if (accessFlags & BufferAccessFlags::CpuAccessRequired)
        {
            bufferAccessflags |= AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED;
        }
        if (accessFlags & BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)
        {
            bufferAccessflags |= AMDGPU_GEM_CREATE_CPU_GTT_USWC;
        }
        if (accessFlags & BufferAccessFlags::NoCpuAccess)
        {
            bufferAccessflags |= AMDGPU_GEM_CREATE_NO_CPU_ACCESS;
        }
        if (accessFlags & BufferAccessFlags::InitializeToZero && domain == BufferDomain::Vram)
        {
            bufferAccessflags |= AMDGPU_GEM_CREATE_VRAM_CLEARED;
        }
        return bufferAccessflags;
    }

    static inline enum amdgpu_bo_handle_type convertSharedHandleType(SharedHandleType type)
    {
        switch (type)
        {
        case SharedHandleType::Kms:
            return amdgpu_bo_handle_type_kms;
        case SharedHandleType::DmaBufFileDescriptor:
            return amdgpu_bo_handle_type_dma_buf_fd;
        default:
            return amdgpu_bo_handle_type_dma_buf_fd;
        }
    }

    bool Buffer::allocate(uint64_t size, uint32_t alignment, BufferDomain domain, BufferAccessFlags accessFlags)
    {
        this->size = size;

        amdgpu_bo_alloc_request request = {};
        request.alloc_size = size;
        request.phys_alignment = alignment ? alignment : 4096;

        if (device->info.isIntegrated())
        {
            domain = BufferDomain::GttAndVram;
        }

        uint32_t domainFlags = convertDomain(domain);
        request.preferred_heap = domainFlags;

        uint32_t bufferAccessflags = convertBufferAccess(accessFlags, domain);
        request.flags = bufferAccessflags;

        amdgpu_bo_handle bufferObject = nullptr;
        if (amdgpu_bo_alloc(device->getDevice(), &request, &bufferObject) < 0)
        {
            destroy();
            return false;
        }

        bufferObjectHandle = bufferObject;
        return true;
    }

    bool Buffer::destroy()
    {
        if (cpuAddress && bufferObjectHandle)
        {
            if (amdgpu_bo_cpu_unmap((amdgpu_bo_handle)(bufferObjectHandle)) < 0)
            {
                return false;
            }
            cpuAddress = nullptr;
        }

        if (bufferObjectHandle)
        {
            if (amdgpu_bo_free((amdgpu_bo_handle)(bufferObjectHandle)) < 0)
            {
                return false;
            }
            bufferObjectHandle = nullptr;
        }
        size = 0;
        return true;
    }

    void *Buffer::map()
    {
        if (!cpuAddress && bufferObjectHandle)
        {
            if (amdgpu_bo_cpu_map((amdgpu_bo_handle)(bufferObjectHandle), &cpuAddress) < 0)
            {
                return nullptr;
            }
        }
        return cpuAddress;
    }

    bool Buffer::unmap()
    {
        if (!cpuAddress || !bufferObjectHandle)
        {
            return false;
        }
        if (amdgpu_bo_cpu_unmap((amdgpu_bo_handle)(bufferObjectHandle)) < 0)
        {
            return false;
        }
        cpuAddress = nullptr;
        return true;
    }

    bool Buffer::waitForIdle(uint64_t timeoutNanoseconds, bool &busy)
    {
        if (!bufferObjectHandle)
        {
            return true;
        }

        busy = false;
        if (amdgpu_bo_wait_for_idle((amdgpu_bo_handle)(bufferObjectHandle), timeoutNanoseconds, &busy) < 0)
        {
            return false;
        }

        return true;
    }

    bool Buffer::queryInfo(BufferInfo &info)
    {
        if (!bufferObjectHandle)
        {
            return false;
        }

        amdgpu_bo_info amdgpuInfo = {};
        if (amdgpu_bo_query_info((amdgpu_bo_handle)(bufferObjectHandle), &amdgpuInfo) < 0)
        {
            return false;
        }

        info.allocationSizeBytes = amdgpuInfo.alloc_size;
        info.physicalAlignmentBytes = amdgpuInfo.phys_alignment;
        info.preferredDomain = convertDomainFromAmdgpu(amdgpuInfo.preferred_heap);
        info.allocationFlags = amdgpuInfo.alloc_flags;
        info.metadata.flags = amdgpuInfo.metadata.flags;
        info.metadata.tilingInfo = amdgpuInfo.metadata.tiling_info;
        std::memcpy(info.metadata.data, amdgpuInfo.metadata.umd_metadata, sizeof(info.metadata.data));

        return true;
    }

    bool Buffer::exportBuffer(SharedHandleType type, uint32_t &sharedHandle)
    {
        if (!bufferObjectHandle)
        {
            return false;
        }

        enum amdgpu_bo_handle_type handleType = convertSharedHandleType(type);
        if (amdgpu_bo_export((amdgpu_bo_handle)(bufferObjectHandle), handleType, &sharedHandle) < 0)
        {
            return false;
        }
        return true;
    }

    bool Buffer::importBuffer(SharedHandleType type, uint32_t sharedHandle)
    {
        enum amdgpu_bo_handle_type handleType = convertSharedHandleType(type);
        amdgpu_bo_import_result result = {};
        if (amdgpu_bo_import(device->getDevice(), handleType, sharedHandle, &result) < 0)
        {
            return false;
        }

        bufferObjectHandle = result.buf_handle;
        size = result.alloc_size;
        return true;
    }

    namespace VirtualAddressSpace
    {
        bool allocateRange(Device &device, uint64_t size, uint32_t alignment,
                           uint64_t desiredVirtualAddress, VirtualAddressRange range,
                           uint64_t &allocatedVirtualAddress, VirtualAddressRangeHandle &virtualAddressRangeHandle)
        {
            uint32_t addressRange = convertVirtualAddressRange(range);
            amdgpu_va_handle handle = nullptr;
            if (amdgpu_va_range_alloc(device.getDevice(),
                                      amdgpu_gpu_va_range_general,
                                      size, alignment, desiredVirtualAddress,
                                      &allocatedVirtualAddress,
                                      &handle,
                                      addressRange) != 0)
            {
                return false;
            }

            virtualAddressRangeHandle.handle = handle;
            return true;
        }

        bool freeRange(VirtualAddressRangeHandle virtualAddressRangeHandle)
        {
            if (!virtualAddressRangeHandle.handle)
            {
                return true;
            }
            if (amdgpu_va_range_free((amdgpu_va_handle)(virtualAddressRangeHandle.handle)) != 0)
            {
                return false;
            }
            return true;
        }

        bool map(Device &device, BufferObjectHandle bufferObjectHandle, uint64_t bufferOffset, uint64_t size,
                 uint64_t virtualAddress, BufferMapFlags mapFlags, MemoryType memoryType)
        {
            uint64_t virtualAddressFlags = convertVirtualAddressFlags(mapFlags);
            uint64_t memoryTypeFlags = convertMemoryType(memoryType);
            uint64_t flags = virtualAddressFlags | memoryTypeFlags;

            amdgpu_bo_handle bufferObject = (amdgpu_bo_handle)(bufferObjectHandle.handle);
            if (amdgpu_bo_va_op_raw(device.getDevice(), bufferObject, bufferOffset,
                                    size, virtualAddress, flags, AMDGPU_VA_OP_MAP) < 0)
            {
                return false;
            }
            return true;
        }

        bool unmap(Device &device, BufferObjectHandle bufferObjectHandle, uint64_t bufferOffset, uint64_t size,
                   uint64_t virtualAddress)
        {
            amdgpu_bo_handle bufferObject = (amdgpu_bo_handle)(bufferObjectHandle.handle);
            if (amdgpu_bo_va_op_raw(device.getDevice(), bufferObject, bufferOffset,
                                    size, virtualAddress, 0, AMDGPU_VA_OP_UNMAP) < 0)
            {
                return false;
            }
            return true;
        }

        bool reservePrt(Device &device, uint64_t size, uint64_t virtualAddress, MemoryType memoryType)
        {
            uint64_t flags = AMDGPU_VM_PAGE_PRT | convertMemoryType(memoryType);
            if (amdgpu_bo_va_op_raw(device.getDevice(), nullptr, 0,
                                    size, virtualAddress, flags, AMDGPU_VA_OP_MAP) < 0)
            {
                return false;
            }
            return true;
        }

        bool replacePrt(Device &device, BufferObjectHandle bufferObjectHandle, uint64_t bufferOffset, uint64_t size,
                        uint64_t virtualAddress, BufferMapFlags mapFlags, MemoryType memoryType)
        {
            amdgpu_bo_handle bufferObject = (amdgpu_bo_handle)(bufferObjectHandle.handle);
            uint64_t operations = (bufferObject != nullptr)
                                      ? convertVirtualAddressFlags(mapFlags)
                                      : AMDGPU_VM_PAGE_PRT;
            uint64_t flags = operations | convertMemoryType(memoryType);

            if (amdgpu_bo_va_op_raw(device.getDevice(), bufferObject, bufferOffset,
                                    size, virtualAddress, flags, AMDGPU_VA_OP_REPLACE) < 0)
            {
                return false;
            }
            return true;
        }

        bool discardPrt(Device &device, uint64_t size, uint64_t virtualAddress)
        {
            constexpr uint64_t operations = AMDGPU_VM_PAGE_READABLE | AMDGPU_VM_PAGE_WRITEABLE | AMDGPU_VM_PAGE_EXECUTABLE;
            if (amdgpu_bo_va_op_raw(device.getDevice(), nullptr, 0,
                                    size, virtualAddress, operations, AMDGPU_VA_OP_CLEAR) < 0)
            {
                return false;
            }
            return true;
        }
    }

    bool SparseBuffer::init(Device &device, uint64_t size, MemoryType memoryType)
    {
        if (this->device && !destroy())
            return false;

        if (!device.info.hasSparse || size == 0)
            return false;

        const uint32_t pageSize = device.info.gartPageSize ? device.info.gartPageSize : 4096;
        if ((pageSize & (pageSize - 1)) != 0 || size % pageSize != 0)
            return false;

        const uint64_t pageCount = size / pageSize;
        uint8_t *committedPages = static_cast<uint8_t *>(calloc(pageCount, sizeof(uint8_t)));
        if (!committedPages)
            return false;

        this->device = &device;
        this->size = size;
        this->pageSize = pageSize;
        this->pageCount = pageCount;
        this->memoryType = memoryType;
        this->committedPages = committedPages;

        if (!VirtualAddressSpace::allocateRange(device, size, pageSize, 0,
                                                VirtualAddressRange::None,
                                                gpuVirtualAddress, vaRange))
        {
            destroy();
            return false;
        }

        if (!VirtualAddressSpace::reservePrt(device, size, gpuVirtualAddress, memoryType))
        {
            destroy();
            return false;
        }

        prtReserved = true;
        return true;
    }

    bool SparseBuffer::destroy()
    {
        if (prtReserved)
        {
            if (!VirtualAddressSpace::discardPrt(*device, size, gpuVirtualAddress))
                return false;
            prtReserved = false;
        }

        if (vaRange.isValid())
        {
            if (!VirtualAddressSpace::freeRange(vaRange))
                return false;
            vaRange = {};
        }

        free(committedPages);
        committedPages = nullptr;
        device = nullptr;
        gpuVirtualAddress = 0;
        size = 0;
        pageCount = 0;
        pageSize = 0;
        memoryType = MemoryType::Default;
        return true;
    }

    bool SparseBuffer::validateRange(uint64_t offset, uint64_t rangeSize) const
    {
        return device && rangeSize != 0 && offset <= size && rangeSize <= size - offset &&
               offset % pageSize == 0 && rangeSize % pageSize == 0;
    }

    bool SparseBuffer::bind(Buffer &backingBuffer, uint64_t backingOffset,
                            uint64_t sparseOffset, uint64_t rangeSize,
                            BufferMapFlags mapFlags)
    {
        if (!validateRange(sparseOffset, rangeSize) ||
            !backingBuffer.isValid() || backingBuffer.getDevice() != device ||
            backingOffset % pageSize != 0 || backingOffset > backingBuffer.getSize() ||
            rangeSize > backingBuffer.getSize() - backingOffset)
            return false;

        if (!VirtualAddressSpace::replacePrt(*device, backingBuffer.getHandle(), backingOffset,
                                             rangeSize, gpuVirtualAddress + sparseOffset,
                                             mapFlags, memoryType))
            return false;

        const uint64_t firstPage = sparseOffset / pageSize;
        const uint64_t pageCount = rangeSize / pageSize;
        for (uint64_t page = 0; page < pageCount; ++page)
            committedPages[firstPage + page] = 1;

        return true;
    }

    bool SparseBuffer::unbind(uint64_t sparseOffset, uint64_t rangeSize)
    {
        if (!validateRange(sparseOffset, rangeSize))
            return false;

        const BufferObjectHandle noBuffer = {};
        if (!VirtualAddressSpace::replacePrt(*device, noBuffer, 0, rangeSize,
                                             gpuVirtualAddress + sparseOffset,
                                             BufferMapFlags::MapReadable, memoryType))
            return false;

        const uint64_t firstPage = sparseOffset / pageSize;
        const uint64_t pageCount = rangeSize / pageSize;
        for (uint64_t page = 0; page < pageCount; ++page)
            committedPages[firstPage + page] = 0;

        return true;
    }

    bool SparseBuffer::isRangeCommitted(uint64_t sparseOffset, uint64_t rangeSize) const
    {
        if (!validateRange(sparseOffset, rangeSize))
            return false;

        const uint64_t firstPage = sparseOffset / pageSize;
        const uint64_t pageCount = rangeSize / pageSize;
        for (uint64_t page = 0; page < pageCount; ++page)
        {
            if (!committedPages[firstPage + page])
                return false;
        }
        return true;
    }
}
