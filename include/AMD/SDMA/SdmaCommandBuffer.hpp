#pragma once
#include "AMD/AmdGpuCommandBuffer.hpp"

namespace GPU
{
    namespace Amd
    {
        namespace Sdma
        {
            bool writeCopyPacket(
                GPU::Amd::Device& device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t sourceAddress,
                uint64_t destinationAddress,
                uint64_t remainingBytes);
        }
    }
}