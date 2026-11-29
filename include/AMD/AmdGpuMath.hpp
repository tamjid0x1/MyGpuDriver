#pragma once

#include <cstdint>

namespace GPU
{
    namespace Amd
    {
        inline bool isPowerOfTwo(uint64_t value)
        {
            return (value != 0) && ((value & (value - 1)) == 0);
        }

        inline uint32_t calculateLog2(uint64_t value)
        {
            uint32_t log2Value = 0;
            while (value > 1)
            {
                value >>= 1;
                ++log2Value;
            }
            return log2Value;
        }

        inline uint32_t roundUpQuotient(uint32_t dividend, uint32_t divisor)
        {
            return (dividend + divisor - 1) / divisor;
        }

        inline bool testAnyFlagSet(uint32_t value, uint32_t flags)
        {
            return (value & flags) != 0;
        }

        inline bool testAllFlagsSet(uint32_t value, uint32_t flags)
        {
            return (value & flags) == flags;
        }
    }
}
