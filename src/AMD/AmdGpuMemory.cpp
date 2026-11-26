#include "AMD/AmdGpuMemory.hpp"

namespace GPU::Amd
{
    bool Buffer::allocate(Device &device, uint64_t size, uint32_t alignment, BufferDomain domain, BufferAccessFlags accessFlags){
        this->size = size;

        amdgpu_bo_alloc_request request = {};
        request.alloc_size = size;
        request.phys_alignment = alignment ? alignment : 4096;

        if (device.info.isIntegrated())
        {
            domain = BufferDomain::GttAndVram;
        }

        uint32_t domainFlags = 0;
        switch (domain)
        {
        case BufferDomain::Gtt:
            domainFlags = AMDGPU_GEM_DOMAIN_GTT;
            break;
        case BufferDomain::Vram:
            domainFlags = AMDGPU_GEM_DOMAIN_VRAM;
            break;
        case BufferDomain::GttAndVram:
            domainFlags = AMDGPU_GEM_DOMAIN_GTT | AMDGPU_GEM_DOMAIN_VRAM;
            break;
        }

        request.preferred_heap = domainFlags;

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

        request.flags = bufferAccessflags;

        if (amdgpu_bo_alloc(device.getDevice(), &request, &bufferObjectHandle) < 0)
        {
            destroy();
            return false;
        }

        return true;
    }

    bool Buffer::destroy(){
        if (bufferObjectHandle){
            if (amdgpu_bo_free(bufferObjectHandle) < 0){
                return false;
            }
            bufferObjectHandle = nullptr;
        }
        return true;
    }

    bool VirtualMapping::bind(Device &device, Buffer& buffer, uint64_t size, uint64_t bufferOffset, uint32_t alignment,
                    uint64_t virtualAddress, BufferMapFlags mapFlags, VirtualAddressRange range)
    {
        if (bufferOffset > buffer.getSize() || size > buffer.getSize() - bufferOffset){
            return false;
        }

        uint32_t addressRange = 0;
        switch (range){
            case VirtualAddressRange::Low : {
                addressRange |= AMDGPU_VA_RANGE_32_BIT;
                break;
            }
            case VirtualAddressRange::High : {
                addressRange |= AMDGPU_VA_RANGE_HIGH;
                break;
            }
            case VirtualAddressRange::None :{
                break;
            }
        }
        uint64_t allocatedVirtualAddress = 0;
        if (amdgpu_va_range_alloc(device.getDevice(),
                                  amdgpu_gpu_va_range_general,
                                  size, alignment, virtualAddress,
                                  &allocatedVirtualAddress,
                                  &virtualAddressRangeHandle,
                                  addressRange) != 0)
        {
            return false;
        }

        gpuAddress = allocatedVirtualAddress;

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

        if (amdgpu_bo_va_op(buffer.getHandle(), bufferOffset,
                            size, gpuAddress, virtualAddressFlags, AMDGPU_VA_OP_MAP) < 0)
        {
            if (virtualAddressRangeHandle){
                if (amdgpu_va_range_free(virtualAddressRangeHandle) != 0){
                    return false;
                }
                virtualAddressRangeHandle = nullptr;
            }

            return false;
        }

        this->buffer = buffer;
        this->size = size;
        this->bufferOffset = bufferOffset;

        return true;
    }

    void *VirtualMapping::map()
    {
        if (!cpuAddress && buffer.getHandle())
        {
            if (amdgpu_bo_cpu_map(buffer.getHandle(), &cpuAddress) < 0){
                return nullptr;
            }
        }
        return (uint8_t*)cpuAddress + bufferOffset;
    }

    bool VirtualMapping::unmap()
    {
        if (!cpuAddress)
        {
            return false;
        }
        if (amdgpu_bo_cpu_unmap(buffer.getHandle()) < 0)
        {
            return false;
        }
        cpuAddress = nullptr;
        return true;
    }

    bool VirtualMapping::unbind()
    {
        if (buffer.getHandle() && gpuAddress)
        {
            if (amdgpu_bo_va_op(buffer.getHandle(), bufferOffset,
                                size, gpuAddress, 0, AMDGPU_VA_OP_UNMAP) < 0)
            {
                return false;
            }
        }

        if (virtualAddressRangeHandle)
        {
            if (amdgpu_va_range_free(virtualAddressRangeHandle) != 0){
                return false;
            }
            virtualAddressRangeHandle = nullptr;
        }
        gpuAddress = 0;
        this->size = 0;

        return true;
    }
}