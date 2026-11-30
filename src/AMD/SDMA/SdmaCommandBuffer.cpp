#include "AMD/SDMA/SdmaCommandBuffer.hpp"
#include "AMD/SDMA/SdmaPackets.hpp"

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
                uint64_t remainingBytes)
            {
                if (commandBuffer.getQueueType() != GPU::Amd::QueueType::Dma){
                    return false;
                }

                uint32_t sdmaMajorVersion = device.info.sdmaIpInfo.level.major;
                uint32_t sdmaMinorVersion = device.info.sdmaIpInfo.level.minor;
                if (sdmaMajorVersion < 2 || remainingBytes == 0)
                {
                    return false;
                }

                if (((sourceAddress | destinationAddress | remainingBytes) & 0x3u) != 0)
                {
                    return false;
                }

                const uint32_t maxPacketBytes = getMaxLinearCopyBytes(sdmaMajorVersion, sdmaMinorVersion);
                const uint32_t packetBytes = static_cast<uint32_t>(
                    (remainingBytes < maxPacketBytes) ? remainingBytes : maxPacketBytes);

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

                if (!commandBuffer.writeDwords(packet, 7)){
                    return false;
                }

                return true;
            }
        }
    }
}