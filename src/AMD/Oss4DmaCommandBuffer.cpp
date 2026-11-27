#include "AMD/Oss4DmaCommandBuffer.hpp"

namespace GPU::Amd
{
    bool Oss4DmaCommandBuffer::writeFillMemoryCmd(uint64_t dstGpuVa, uint32_t fillData, uint64_t byteSize)
    {
        if ((dstGpuVa & 0x3) != 0 || (byteSize & 0x3) != 0)
        {
            return false;
        }

        // SDMA 4.0 Constant Fill Packet (5 DWORDs):
        // DW0: op:8 (11), sub_op:8 (0), sw:2 (0), fillsize:2 (2 = dword fill) -> (2U << 30) | 11U
        // DW1: dst_addr_lo (31:0)
        // DW2: dst_addr_hi (63:32)
        // DW3: fillData (32-bit constant)
        // DW4: count:22 (byteSize - 1)
        uint32_t dwords[5];
        dwords[0] = (2U << 30) | (Oss4::Opcode::ConstantFill & 0xFFU);
        dwords[1] = static_cast<uint32_t>(dstGpuVa & 0xFFFFFFFFULL);
        dwords[2] = static_cast<uint32_t>((dstGpuVa >> 32) & 0xFFFFFFFFULL);
        dwords[3] = fillData;
        dwords[4] = static_cast<uint32_t>((byteSize - 1) & 0x3FFFFFU);

        return writeDwords(dwords, 5);
    }

    bool Oss4DmaCommandBuffer::writeCopyGpuMemoryCmd(uint64_t srcGpuVa, uint64_t dstGpuVa, uint64_t byteSize)
    {
        if ((srcGpuVa & 0x3) != 0 || (dstGpuVa & 0x3) != 0)
        {
            return false;
        }

        // SDMA 4.0 Linear Copy Packet (7 DWORDs):
        // DW0: op:8 (1), sub_op:8 (0 = linear)
        // DW1: count:22 (byteSize - 1)
        // DW2: parameters:32 (0 for standard linear copy)
        // DW3: src_addr_lo (31:0)
        // DW4: src_addr_hi (63:32)
        // DW5: dst_addr_lo (31:0)
        // DW6: dst_addr_hi (63:32)
        uint32_t dwords[7];
        dwords[0] = (Oss4::SubOpcode::CopyLinear << 8) | (Oss4::Opcode::Copy & 0xFFU);
        dwords[1] = static_cast<uint32_t>((byteSize - 1) & 0x3FFFFFU);
        dwords[2] = 0;
        dwords[3] = static_cast<uint32_t>(srcGpuVa & 0xFFFFFFFFULL);
        dwords[4] = static_cast<uint32_t>((srcGpuVa >> 32) & 0xFFFFFFFFULL);
        dwords[5] = static_cast<uint32_t>(dstGpuVa & 0xFFFFFFFFULL);
        dwords[6] = static_cast<uint32_t>((dstGpuVa >> 32) & 0xFFFFFFFFULL);

        return writeDwords(dwords, 7);
    }
}
