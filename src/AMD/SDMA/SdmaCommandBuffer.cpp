#include "AMD/SDMA/SdmaCommandBuffer.hpp"
#include "AMD/SDMA/SdmaPackets.hpp"

namespace GPU
{
    namespace Amd
    {
        namespace Sdma
        {
            bool WriteCopyPacket(
                GPU::Amd::Device &device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t sourceAddress,
                uint64_t destinationAddress,
                uint64_t remainingBytes, uint64_t &written)
            {
                written = 0;

                if (commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma)
                {
                    return false;
                }

                uint32_t sdmaMajorVersion = device.info.sdmaIpInfo().level.major;
                uint32_t sdmaMinorVersion = device.info.sdmaIpInfo().level.minor;
                if (sdmaMajorVersion < 2 || remainingBytes == 0)
                {
                    return false;
                }

                uint64_t alignmentMask = ~uint64_t{0};
                if (((sourceAddress & 0x3u) == 0) &&
                    ((destinationAddress & 0x3u) == 0) &&
                    (remainingBytes > 4) &&
                    ((remainingBytes & 0x3u) != 0))
                {
                    alignmentMask = ~uint64_t{3};
                }

                const uint32_t maxPacketBytes = getMaxLinearCopyBytes(sdmaMajorVersion, sdmaMinorVersion);
                const uint64_t alignedBytes = (remainingBytes >= 4)
                                                  ? (remainingBytes & alignmentMask)
                                                  : remainingBytes;
                const uint32_t packetBytes = static_cast<uint32_t>(
                    (alignedBytes < maxPacketBytes) ? alignedBytes : maxPacketBytes);

                const uint32_t countField = (sdmaMajorVersion >= 4) ? packetBytes - 1 : packetBytes;

                uint32_t packet[7] = {
                    makePacketHeader(OpcodeCopy, CopySubOpcodeLinear),
                    countField,
                    0,
                    static_cast<uint32_t>(sourceAddress),
                    static_cast<uint32_t>(sourceAddress >> 32),
                    static_cast<uint32_t>(destinationAddress),
                    static_cast<uint32_t>(destinationAddress >> 32),
                };

                if (!commandBuffer.writeDwords(packet, 7))
                {
                    return false;
                }

                written = packetBytes;

                return true;
            }

            bool CopyMemory(
                GPU::Amd::Device &device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t sourceAddress,
                uint64_t destinationAddress,
                uint64_t size)
            {
                while (size > 0)
                {
                    uint64_t written = 0;
                    if (!WriteCopyPacket(device, commandBuffer, sourceAddress, destinationAddress, size, written) ||
                        (written == 0))
                    {
                        return false;
                    }
                    size -= written;
                    sourceAddress += written;
                    destinationAddress += written;
                }
                return true;
            }

            bool WriteConstantFillPacket(
                GPU::Amd::Device &device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint64_t remainingBytes,
                uint32_t value,
                uint64_t &written)
            {
                written = 0;

                if (commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma)
                {
                    return false;
                }

                const uint32_t sdmaMajorVersion = device.info.sdmaIpInfo().level.major;
                const uint32_t sdmaMinorVersion = device.info.sdmaIpInfo().level.minor;
                if ((sdmaMajorVersion < 2) ||
                    ((sdmaMajorVersion == 2) && (sdmaMinorVersion < 4)) ||
                    (remainingBytes == 0))
                {
                    return false;
                }

                if (((address | remainingBytes) & 0x3u) != 0)
                {
                    return false;
                }

                const uint64_t maxPacketBytes = getMaxConstantFillBytes(sdmaMajorVersion);
                const uint32_t packetBytes = static_cast<uint32_t>(
                    (remainingBytes < maxPacketBytes) ? remainingBytes : maxPacketBytes);

                uint32_t packet[ConstantFillPacketDwordCount] = {
                    makePacketHeader(OpcodeConstantFill, 0) | (ConstantFillSizeDwords << 30),
                    static_cast<uint32_t>(address),
                    static_cast<uint32_t>(address >> 32),
                    value,
                    packetBytes - 1,
                };

                if (!commandBuffer.writeDwords(packet, ConstantFillPacketDwordCount))
                {
                    return false;
                }

                written = packetBytes;
                return true;
            }

            bool FillMemory(
                GPU::Amd::Device &device,
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint64_t size,
                uint32_t value)
            {
                while (size > 0)
                {
                    uint64_t written = 0;
                    if (!WriteConstantFillPacket(device, commandBuffer, address, size, value, written) ||
                        (written == 0))
                    {
                        return false;
                    }

                    size -= written;
                    address += written;
                }

                return true;
            }

            bool WriteDataHead(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint32_t count)
            {
                if ((commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma) ||
                    (count == 0) ||
                    ((address & 0x3u) != 0))
                {
                    return false;
                }

                const uint32_t packet[WriteDataHeadPacketDwordCount] = {
                    makePacketHeader(OpcodeWrite, WriteSubOpcodeLinear),
                    static_cast<uint32_t>(address),
                    static_cast<uint32_t>(address >> 32),
                    count - 1,
                };

                return commandBuffer.writeDwords(packet, WriteDataHeadPacketDwordCount);
            }

            bool WriteData(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                const uint32_t *data,
                uint32_t count)
            {
                if ((data == nullptr) || (count == 0))
                {
                    return false;
                }

                if (!WriteDataHead(commandBuffer, address, count))
                {
                    return false;
                }

                return commandBuffer.writeDwords(data, count);
            }

            bool EmitNop(GPU::Amd::CommandBuffer &commandBuffer)
            {
                if (commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma)
                {
                    return false;
                }

                const uint32_t packet[NopPacketDwordCount] = {
                    makePacketHeader(OpcodeNop, 0),
                };

                return commandBuffer.writeDwords(packet, NopPacketDwordCount);
            }

            bool EmitWriteTimestamp(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address)
            {
                if ((commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma) ||
                    ((address & 0x7u) != 0))
                {
                    return false;
                }

                const uint32_t packet[WriteTimestampPacketDwordCount] = {
                    makePacketHeader(OpcodeTimestamp, TimestampSubOpcodeGetGlobalTimestamp),
                    static_cast<uint32_t>(address),
                    static_cast<uint32_t>(address >> 32),
                };

                return commandBuffer.writeDwords(packet, WriteTimestampPacketDwordCount);
            }

            bool EmitFence(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint64_t address,
                uint32_t fenceValue)
            {
                if ((commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma) ||
                    ((address & 0x3u) != 0))
                {
                    return false;
                }

                const uint32_t packet[FencePacketDwordCount] = {
                    makePacketHeader(OpcodeFence, 0, FenceMtypeUc),
                    static_cast<uint32_t>(address),
                    static_cast<uint32_t>(address >> 32),
                    fenceValue,
                };

                return commandBuffer.writeDwords(packet, FencePacketDwordCount);
            }

            bool EmitWaitMem(
                GPU::Amd::CommandBuffer &commandBuffer,
                uint32_t operation,
                uint64_t address,
                uint32_t reference,
                uint32_t mask)
            {
                if ((commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma) ||
                    (operation > MaxWaitOperation) ||
                    ((address & 0x3u) != 0))
                {
                    return false;
                }

                const uint32_t packet[WaitMemPacketDwordCount] = {
                    makePacketHeader(OpcodePollRegmem, 0) |
                        (operation << 28) |
                        PollMem,
                    static_cast<uint32_t>(address),
                    static_cast<uint32_t>(address >> 32),
                    reference,
                    mask,
                    PollInterval160Clk | (PollRetryIndefinitely << 16),
                };

                return commandBuffer.writeDwords(packet, WaitMemPacketDwordCount);
            }
        }
    }
}
