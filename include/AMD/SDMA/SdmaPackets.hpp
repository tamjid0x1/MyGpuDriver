#pragma once

#include <cstdint>

namespace GPU::Amd::Sdma
{
    inline constexpr uint32_t OpcodeCopy = 0x1;
    inline constexpr uint32_t CopySubOpcodeLinear = 0x0;
    inline constexpr uint32_t LinearCopyPacketDwordCount = 7;

    inline constexpr uint32_t MaxLinearCopyBytesV20 = 0x003fff00;
    inline constexpr uint32_t MaxLinearCopyBytesV52 = 0x3fffff00;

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
}
