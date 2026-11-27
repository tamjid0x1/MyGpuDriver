#pragma once
#include "AMD/DmaCommandBuffer.hpp"
#include <cstdint>

namespace GPU::Amd
{
    namespace Oss4
    {
        namespace Opcode
        {
            inline constexpr uint32_t Nop = 0;
            inline constexpr uint32_t Copy = 1;
            inline constexpr uint32_t ConstantFill = 11;
        }

        namespace SubOpcode
        {
            inline constexpr uint32_t CopyLinear = 0;
        }
    }

    class Oss4DmaCommandBuffer final : public DmaCommandBuffer
    {
    public:
        virtual ~Oss4DmaCommandBuffer() override = default;

    protected:
        virtual bool writeCopyGpuMemoryCmd(uint64_t srcGpuVa, uint64_t dstGpuVa, uint64_t byteSize) override;
        virtual bool writeFillMemoryCmd(uint64_t dstGpuVa, uint32_t fillData, uint64_t byteSize) override;
    };
}
