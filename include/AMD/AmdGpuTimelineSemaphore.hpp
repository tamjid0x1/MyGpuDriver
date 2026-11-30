#pragma once

#include <cstdint>
#include "AmdGpuDevice.hpp"

namespace GPU::Amd
{
    class TimelineSemaphore
    {
    public:
        bool init(Device &device, uint64_t initialValue = 0);
        bool destroy();

        bool signal(uint64_t value);
        bool wait(uint64_t value, uint64_t timeoutNanoseconds);
        bool getValue(uint64_t &value) const;

        bool isInitialized() const
        {
            return device != nullptr && syncObject != 0;
        }

    private:
        friend class Queue;

        Device *device = nullptr;
        uint32_t syncObject = 0;
    };
}
