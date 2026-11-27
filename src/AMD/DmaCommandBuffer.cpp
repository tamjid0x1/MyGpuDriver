#include "AMD/DmaCommandBuffer.hpp"

namespace GPU::Amd
{
    bool DmaCommandBuffer::copyMemory(uint64_t srcGpuVa, uint64_t dstGpuVa, uint64_t byteSize)
    {
        if (!isRecording() || byteSize == 0)
        {
            return false;
        }

        return writeCopyGpuMemoryCmd(srcGpuVa, dstGpuVa, byteSize);
    }

    bool DmaCommandBuffer::fillMemory(uint64_t dstGpuVa, uint32_t fillData, uint64_t byteSize)
    {
        if (!isRecording() || byteSize == 0)
        {
            return false;
        }

        return writeFillMemoryCmd(dstGpuVa, fillData, byteSize);
    }
}
