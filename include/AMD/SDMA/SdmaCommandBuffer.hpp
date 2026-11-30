#pragma once
#include "AMD/AmdGpuCommandBuffer.hpp"

namespace GPU
{
    namespace Amd
    {
        namespace Sdma
        {
            bool WriteCopyPacket(
                GPU::Amd::Device& device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t sourceAddress,
                uint64_t destinationAddress,
                uint64_t remainingBytes, uint64_t& written);

            bool CopyMemory(
                GPU::Amd::Device& device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t sourceAddress,
                uint64_t destinationAddress,
                uint64_t size);

            bool WriteConstantFillPacket(
                GPU::Amd::Device& device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint64_t remainingBytes,
                uint32_t value,
                uint64_t& written);

            bool FillMemory(
                GPU::Amd::Device& device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint64_t size,
                uint32_t value);

            bool WriteDataHead(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint32_t count);

            bool WriteData(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                const uint32_t *data,
                uint32_t count);

            bool EmitNop(
                GPU::Amd::CommandBuffer &commandBuffer);

            bool EmitWriteTimestamp(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address);

            bool EmitFence(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint32_t fenceValue);

            // Records an indefinite SDMA memory poll. The condition must be
            // made true by other work before the command buffer can complete.
            bool EmitWaitMem(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint32_t operation,
                uint64_t address,
                uint32_t reference,
                uint32_t mask);
        }
    }
}
