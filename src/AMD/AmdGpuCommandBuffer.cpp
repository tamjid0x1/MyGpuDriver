#include "AMD/AmdGpuCommandBuffer.hpp"
#include <cstring>

namespace GPU::Amd
{
    bool CommandBuffer::init(Device &device, QueueType queueType, uint64_t bufferSize, uint64_t desiredGpuAddress)
    {
        if (this->device != nullptr)
        {
            destroy();
        }

        this->device = &device;
        this->queueType = queueType;

        // Query indirect buffer alignment requirements for this queue type
        uint64_t startAlignBytes = 32;
        uint32_t sizeAlignDw = 8;
        switch (queueType)
        {
        case QueueType::Universal:
            startAlignBytes = device.info.graphicsIpInfo().indirectBufferAlignment.startAlignmentBytes;
            sizeAlignDw = static_cast<uint32_t>(device.info.graphicsIpInfo().indirectBufferAlignment.sizeAlignmentDwords);
            break;
        case QueueType::Compute:
            startAlignBytes = device.info.computeIpInfo().indirectBufferAlignment.startAlignmentBytes;
            sizeAlignDw = static_cast<uint32_t>(device.info.computeIpInfo().indirectBufferAlignment.sizeAlignmentDwords);
            break;
        case QueueType::Dma:
            startAlignBytes = device.info.sdmaIpInfo().indirectBufferAlignment.startAlignmentBytes;
            sizeAlignDw = static_cast<uint32_t>(device.info.sdmaIpInfo().indirectBufferAlignment.sizeAlignmentDwords);
            break;
        }

        if (startAlignBytes == 0) startAlignBytes = 32;
        if (sizeAlignDw == 0) sizeAlignDw = 8;
        this->sizeAlignmentDwords = sizeAlignDw;

        // Align buffer size to 4KB (page boundary) and at least 4KB
        constexpr uint64_t pageSize = 4096;
        this->bufferSizeBytes = (bufferSize + pageSize - 1) & ~(pageSize - 1);
        this->capacityDwords = static_cast<uint32_t>(this->bufferSizeBytes / sizeof(uint32_t));

        // Allocate physical memory in GTT with CPU visibility
        commandBuffer.init(&device);
        if (!commandBuffer.allocate(this->bufferSizeBytes, static_cast<uint32_t>(startAlignBytes),
                                    BufferDomain::Gtt,
                                    static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                                   BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            destroy();
            return false;
        }

        // Allocate and map GPU Virtual Address
        uint64_t allocatedVa = 0;
        if (!VirtualAddressSpace::allocateRange(device, this->bufferSizeBytes, static_cast<uint32_t>(startAlignBytes),
                                               desiredGpuAddress, VirtualAddressRange::None, allocatedVa, vaRange))
        {
            destroy();
            return false;
        }

        if (!VirtualAddressSpace::map(device, commandBuffer.getHandle(), 0, this->bufferSizeBytes,
                                     allocatedVa,
                                     static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable | BufferMapFlags::MapExecutable)))
        {
            destroy();
            return false;
        }

        this->gpuVirtualAddress = allocatedVa;

        // Map buffer persistently to CPU memory
        this->cpuMappedAddress = static_cast<uint32_t *>(commandBuffer.map());
        if (!this->cpuMappedAddress)
        {
            destroy();
            return false;
        }

        if (!referencedBuffers.init(8))
        {
            destroy();
            return false;
        }

        this->recordedDwords = 0;
        this->recording = false;
        return true;
    }

    void CommandBuffer::destroy()
    {
        if (cpuMappedAddress)
        {
            commandBuffer.unmap();
            cpuMappedAddress = nullptr;
        }

        if (gpuVirtualAddress != 0 && device != nullptr)
        {
            VirtualAddressSpace::unmap(*device, commandBuffer.getHandle(), 0, bufferSizeBytes, gpuVirtualAddress);
            VirtualAddressSpace::freeRange(vaRange);
            gpuVirtualAddress = 0;
        }

        commandBuffer.destroy();
        referencedBuffers.destroy();

        device = nullptr;
        bufferSizeBytes = 0;
        capacityDwords = 0;
        recordedDwords = 0;
        recording = false;
    }

    bool CommandBuffer::begin()
    {
        if (cpuMappedAddress == nullptr)
        {
            return false;
        }

        reset();
        recording = true;
        return true;
    }

    bool CommandBuffer::end()
    {
        if (!recording)
        {
            return false;
        }

        // Pad recorded commands to the hardware's size alignment requirements
        while ((recordedDwords % sizeAlignmentDwords) != 0)
        {
            if (recordedDwords >= capacityDwords)
            {
                return false;
            }
            uint32_t pad = (queueType == QueueType::Dma) ? 0x0 : Pm4Type3NopPad;
            cpuMappedAddress[recordedDwords++] = pad;
        }

        recording = false;
        return true;
    }

    void CommandBuffer::reset()
    {
        recordedDwords = 0;
        recording = false;
        referencedBuffers.destroy();
        referencedBuffers.init(8);

        // Always add the command buffer itself to the referenced list so it gets pinned
        addReferencedBuffer(&commandBuffer);
    }

    bool CommandBuffer::writeDword(uint32_t dword)
    {
        if (!recording || recordedDwords >= capacityDwords)
        {
            return false;
        }

        cpuMappedAddress[recordedDwords++] = dword;
        return true;
    }

    bool CommandBuffer::writeDwords(const uint32_t *dwords, uint32_t count)
    {
        if (!recording || dwords == nullptr || (recordedDwords + count) > capacityDwords)
        {
            return false;
        }

        memcpy(&cpuMappedAddress[recordedDwords], dwords, count * sizeof(uint32_t));
        recordedDwords += count;
        return true;
    }

    bool CommandBuffer::writeNops(uint32_t count)
    {
        if (count == 0)
        {
            return true;
        }

        if (!recording || (recordedDwords + count) > capacityDwords)
        {
            return false;
        }

        if (queueType == QueueType::Dma)
        {
            if (count == 1)
            {
                cpuMappedAddress[recordedDwords++] = 0x0;
                return true;
            }

            // SDMA variable length NOP (count field is body size, excluding 1 DW header)
            uint32_t header = ((count - 1) & 0x3FFFU) << 16;
            cpuMappedAddress[recordedDwords++] = header;
            for (uint32_t i = 1; i < count; i++)
            {
                cpuMappedAddress[recordedDwords++] = 0x0;
            }
            return true;
        }

        if (count == 1)
        {
            cpuMappedAddress[recordedDwords++] = Pm4Type3NopPad;
            return true;
        }

        // Multi-dword PM4 NOP packet
        uint32_t header = makePm4Type3Header(Pm4OpcodeNop, count);
        cpuMappedAddress[recordedDwords++] = header;
        for (uint32_t i = 1; i < count; i++)
        {
            cpuMappedAddress[recordedDwords++] = 0x0;
        }

        return true;
    }

    bool CommandBuffer::addReferencedBuffer(Buffer *buffer)
    {
        if (buffer == nullptr)
        {
            return false;
        }

        return referencedBuffers.pushBack(buffer);
    }
}
