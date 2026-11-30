#pragma once
#include <cstdint>
#include <cstddef>
#include "AmdGpuDevice.hpp"
#include "AmdGpuMemory.hpp"
#include "AmdGpuQueue.hpp"
#include "Vector.hpp"

namespace GPU::Amd
{
    inline constexpr uint32_t Pm4OpcodeNop = 0x10;

    // Header-only Type-3 NOP pad packet.
    inline constexpr uint32_t Pm4Type3NopPad = 0xffff1000u;

    // Encodes a Type-3 PM4 packet header:
    //   bits [1:0]   = predicate / shaderType (0)
    //   bits [15:8]  = opcode
    //   bits [29:16] = count (number of DWORDs in body: totalDwords - 2)
    //   bits [31:30] = type 3 (0b11)
    inline constexpr uint32_t makePm4Type3Header(uint32_t opcode, uint32_t totalDwords)
    {
        uint32_t countField = (totalDwords >= 2) ? (totalDwords - 2) : 0x3FFF;
        return (3U << 30) | ((countField & 0x3FFFU) << 16) | ((opcode & 0xFFU) << 8);
    }

    class CommandBuffer
    {
    public:
        bool init(Device &device, QueueType queueType, uint64_t bufferSize = 64 * 1024, uint64_t desiredGpuAddress = 0);
        void destroy();

        bool begin();
        bool end();
        void reset();

        bool writeDword(uint32_t dword);
        bool writeDwords(const uint32_t *dwords, uint32_t count);
        bool writeNops(uint32_t count);

        bool addReferencedBuffer(Buffer *buffer);

        bool isRecording() const
        {
            return recording;
        }

        uint32_t getDwordCount() const
        {
            return recordedDwords;
        }

        uint64_t getGpuVirtualAddress() const
        {
            return gpuVirtualAddress;
        }

        Buffer *getCommandBuffer()
        {
            return &commandBuffer;
        }

        const Vector<Buffer *> &getReferencedBuffers() const
        {
            return referencedBuffers;
        }

        CommandChunk getCommandChunk() const
        {
            return CommandChunk{gpuVirtualAddress, recordedDwords};
        }

        QueueType getQueueType() const{
            return queueType;
        }

    private:
        Device *device = nullptr;
        QueueType queueType = QueueType::Universal;
        Buffer commandBuffer;
        VirtualAddressRangeHandle vaRange;
        uint64_t gpuVirtualAddress = 0;
        uint64_t bufferSizeBytes = 0;
        uint32_t capacityDwords = 0;
        uint32_t recordedDwords = 0;
        uint32_t sizeAlignmentDwords = 8;
        uint32_t *cpuMappedAddress = nullptr;
        bool recording = false;

        Vector<Buffer *> referencedBuffers;
    };
}
