#pragma once

#include <cstdint>

namespace GPU::Amd::Sdma
{
    inline constexpr uint32_t OpcodeNop = 0x0;
    inline constexpr uint32_t OpcodeCopy = 0x1;
    inline constexpr uint32_t OpcodeWrite = 0x2;
    inline constexpr uint32_t OpcodeFence = 0x5;
    inline constexpr uint32_t OpcodePollRegmem = 0x8;
    inline constexpr uint32_t OpcodeConstantFill = 0xb;
    inline constexpr uint32_t OpcodeTimestamp = 0xd;
    inline constexpr uint32_t CopySubOpcodeLinear = 0x0;
    inline constexpr uint32_t WriteSubOpcodeLinear = 0x0;
    inline constexpr uint32_t TimestampSubOpcodeGetGlobalTimestamp = 0x2;
    inline constexpr uint32_t FenceMtypeUc = 0x3;
    inline constexpr uint32_t PollMem = 1u << 31;
    inline constexpr uint32_t PollInterval160Clk = 0xa;
    inline constexpr uint32_t PollRetryIndefinitely = 0xfff;
    inline constexpr uint32_t MaxWaitOperation = 6;
    inline constexpr uint32_t LinearCopyPacketDwordCount = 7;
    inline constexpr uint32_t WriteDataHeadPacketDwordCount = 4;
    inline constexpr uint32_t ConstantFillPacketDwordCount = 5;
    inline constexpr uint32_t WaitMemPacketDwordCount = 6;
    inline constexpr uint32_t NopPacketDwordCount = 1;
    inline constexpr uint32_t WriteTimestampPacketDwordCount = 3;
    inline constexpr uint32_t FencePacketDwordCount = 4;
    inline constexpr uint32_t ConstantFillSizeDwords = 2;

    inline constexpr uint32_t MaxLinearCopyBytesV20 = 0x003fff00;
    inline constexpr uint32_t MaxLinearCopyBytesV52 = 0x3fffff00;
    inline constexpr uint64_t MaxConstantFillBytesV24 = (1ull << 22);
    inline constexpr uint64_t MaxConstantFillBytesV60 = (1ull << 30);

    inline constexpr uint32_t makePacketHeader(uint32_t opcode, uint32_t subOpcode, uint32_t extra = 0) noexcept
    {
        return ((extra & 0xffffu) << 16) |
               ((subOpcode & 0xffu) << 8) |
               (opcode & 0xffu);
    }

    inline constexpr uint32_t getMaxLinearCopyBytes(uint32_t sdmaMajorVersion, uint32_t sdmaMinorVersion) noexcept
    {
        if ((sdmaMajorVersion > 5) ||
            ((sdmaMajorVersion == 5) && (sdmaMinorVersion >= 2)))
        {
            return MaxLinearCopyBytesV52;
        }

        return MaxLinearCopyBytesV20;
    }

    inline constexpr uint64_t getMaxConstantFillBytes(uint32_t sdmaMajorVersion) noexcept
    {
        if (sdmaMajorVersion >= 6)
        {
            return MaxConstantFillBytesV60;
        }

        return MaxConstantFillBytesV24;
    }
}
