#pragma once

#include <cstdint>
#include "AMD/AmdGpuMemory.hpp"
#include "Vector.hpp"

namespace GPU::Amd
{
    class Device;
    class CommandBuffer;

    class GpuTimer
    {
    public:
        bool init(Device &device);
        bool destroy();

        // Write a global timestamp to the slot identified by index.
        bool mark(CommandBuffer &commandBuffer, uint32_t index);

        // Call after the submissions containing both marks have completed.
        bool calculateElapsedNanoseconds(uint32_t startIndex, uint32_t endIndex,
                                         uint64_t &elapsedNanoseconds) const;

        bool isInitialized() const
        {
            return device != nullptr && timestampStorage.getSize() != 0;
        }

    private:
        struct TimestampStorage
        {
            Buffer buffer;
            VirtualAddressRangeHandle vaRange = {};
            uint64_t gpuAddress = 0;
            volatile uint64_t *mappedTimestamps = nullptr;
            uint8_t *markedSlots = nullptr;
            uint64_t firstIndex = 0;
            uint64_t slotCount = 0;
            bool gpuMapped = false;
        };

        bool addStorage(uint64_t slotCount);
        bool destroyStorage(TimestampStorage &storage);
        TimestampStorage *findStorage(uint32_t index);
        const TimestampStorage *findStorage(uint32_t index) const;

        Device *device = nullptr;
        Vector<TimestampStorage> timestampStorage;
        uint64_t totalSlotCount = 0;
    };
}
