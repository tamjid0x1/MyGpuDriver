#pragma once
#include "AmdGpuCommandBuffer.hpp"
#include <cstdint>

namespace GPU::Amd
{
    class DmaCommandBuffer : public CommandBuffer
    {
    public:
        virtual ~DmaCommandBuffer() override = default;

        bool init(Device &device, uint64_t bufferSize = 64 * 1024, uint64_t desiredGpuAddress = 0)
        {
            return CommandBuffer::init(device, QueueType::Dma, bufferSize, desiredGpuAddress);
        }

        bool copyMemory(uint64_t srcGpuVa, uint64_t dstGpuVa, uint64_t byteSize);
        bool fillMemory(uint64_t dstGpuVa, uint32_t fillData, uint64_t byteSize);

    protected:
        virtual bool writeCopyGpuMemoryCmd(uint64_t srcGpuVa, uint64_t dstGpuVa, uint64_t byteSize) = 0;
        virtual bool writeFillMemoryCmd(uint64_t dstGpuVa, uint32_t fillData, uint64_t byteSize) = 0;
    };
}
