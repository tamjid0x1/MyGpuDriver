#include "AMD/AmdGpuTimer.hpp"
#include "AMD/AmdGpuCommandBuffer.hpp"
#include "AMD/AmdGpuDevice.hpp"
#include "AMD/SDMA/SdmaCommandBuffer.hpp"
#include <cstdlib>
#include <limits>

namespace GPU::Amd
{
    inline constexpr uint64_t InitialTimestampBufferSizeBytes = 4096;
    inline constexpr uint64_t TimestampSizeBytes = sizeof(uint64_t);
    inline constexpr uint64_t NanosecondsPerMillisecond = 1000000;

    bool GpuTimer::init(Device &device)
    {
        if (this->device)
            destroy();

        this->device = &device;
        if (!device.info.hasValidClockCrystalFrequency || device.info.clockCrystalFreq == 0 ||
            !timestampStorage.init(4))
        {
            destroy();
            return false;
        }

        const uint64_t initialSlots = InitialTimestampBufferSizeBytes / TimestampSizeBytes;
        if (!addStorage(initialSlots))
        {
            destroy();
            return false;
        }

        return true;
    }

    bool GpuTimer::destroy()
    {
        bool success = true;
        for (size_t i = 0; i < timestampStorage.getSize(); ++i)
        {
            if (!destroyStorage(timestampStorage[i]))
                success = false;
        }
        timestampStorage.destroy();
        totalSlotCount = 0;
        device = nullptr;
        return success;
    }

    bool GpuTimer::addStorage(uint64_t requestedSlotCount)
    {
        if (!device || requestedSlotCount == 0 ||
            requestedSlotCount > (std::numeric_limits<uint64_t>::max() - 4095) / TimestampSizeBytes)
            return false;

        const uint64_t requestedSize = requestedSlotCount * TimestampSizeBytes;
        const uint64_t allocationSize = (requestedSize + 4095) & ~uint64_t(4095);
        const uint64_t actualSlotCount = allocationSize / TimestampSizeBytes;

        TimestampStorage storage = {};
        storage.firstIndex = totalSlotCount;
        storage.slotCount = actualSlotCount;
        storage.buffer.init(device);

        const BufferAccessFlags cpuAccess = static_cast<BufferAccessFlags>(
            BufferAccessFlags::CpuAccessRequired |
            BufferAccessFlags::CpuUncachedSpeculativeWriteCombining);
        if (!storage.buffer.allocate(allocationSize, 4096, BufferDomain::Gtt, cpuAccess))
        {
            destroyStorage(storage);
            return false;
        }

        if (!VirtualAddressSpace::allocateRange(*device, allocationSize, 4096, 0,
                                                VirtualAddressRange::None,
                                                storage.gpuAddress, storage.vaRange))
        {
            destroyStorage(storage);
            return false;
        }

        const BufferMapFlags gpuAccess = static_cast<BufferMapFlags>(
            BufferMapFlags::MapReadable | BufferMapFlags::MapWritable);
        if (!VirtualAddressSpace::map(*device, storage.buffer.getHandle(), 0,
                                      allocationSize, storage.gpuAddress, gpuAccess))
        {
            destroyStorage(storage);
            return false;
        }
        storage.gpuMapped = true;

        storage.mappedTimestamps = static_cast<volatile uint64_t *>(storage.buffer.map());
        if (!storage.mappedTimestamps)
        {
            destroyStorage(storage);
            return false;
        }

        storage.markedSlots = static_cast<uint8_t *>(calloc(actualSlotCount, sizeof(uint8_t)));
        if (!storage.markedSlots)
        {
            destroyStorage(storage);
            return false;
        }

        if (!timestampStorage.pushBack(storage))
        {
            destroyStorage(storage);
            return false;
        }

        totalSlotCount += actualSlotCount;
        return true;
    }

    bool GpuTimer::destroyStorage(TimestampStorage &storage)
    {
        bool success = true;
        if (device && storage.gpuMapped && storage.buffer.isValid())
        {
            const uint64_t size = storage.slotCount * TimestampSizeBytes;
            if (!VirtualAddressSpace::unmap(*device, storage.buffer.getHandle(), 0,
                                            size, storage.gpuAddress))
                success = false;
            storage.gpuMapped = false;
        }
        if (storage.vaRange.isValid() && !VirtualAddressSpace::freeRange(storage.vaRange))
            success = false;
        if (!storage.buffer.destroy())
            success = false;

        free(storage.markedSlots);
        storage = {};
        return success;
    }

    GpuTimer::TimestampStorage *GpuTimer::findStorage(uint32_t index)
    {
        for (size_t i = 0; i < timestampStorage.getSize(); ++i)
        {
            TimestampStorage &storage = timestampStorage[i];
            if (index >= storage.firstIndex && index - storage.firstIndex < storage.slotCount)
                return &storage;
        }
        return nullptr;
    }

    const GpuTimer::TimestampStorage *GpuTimer::findStorage(uint32_t index) const
    {
        for (size_t i = 0; i < timestampStorage.getSize(); ++i)
        {
            const TimestampStorage &storage = timestampStorage[i];
            if (index >= storage.firstIndex && index - storage.firstIndex < storage.slotCount)
                return &storage;
        }
        return nullptr;
    }

    bool GpuTimer::mark(CommandBuffer &commandBuffer, uint32_t index)
    {
        if (!device || commandBuffer.getQueueType() != QueueType::Dma || !commandBuffer.isRecording())
            return false;

        while (index >= totalSlotCount)
        {
            const uint64_t growthSlotCount = totalSlotCount ? totalSlotCount :
                InitialTimestampBufferSizeBytes / TimestampSizeBytes;
            if (!addStorage(growthSlotCount))
                return false;
        }

        TimestampStorage *storage = findStorage(index);
        if (!storage)
            return false;

        if (!commandBuffer.addReferencedBuffer(&storage->buffer))
            return false;

        const uint64_t slotOffset = static_cast<uint64_t>(index - storage->firstIndex) * TimestampSizeBytes;
        if (!Sdma::EmitWriteTimestamp(commandBuffer, storage->gpuAddress + slotOffset))
            return false;

        storage->markedSlots[index - storage->firstIndex] = 1;
        return true;
    }

    bool GpuTimer::calculateElapsedNanoseconds(uint32_t startIndex, uint32_t endIndex,
                                              uint64_t &elapsedNanoseconds) const
    {
        if (!device || !device->info.hasValidClockCrystalFrequency ||
            device->info.clockCrystalFreq == 0)
            return false;

        const TimestampStorage *startStorage = findStorage(startIndex);
        const TimestampStorage *endStorage = findStorage(endIndex);
        if (!startStorage || !endStorage ||
            !startStorage->markedSlots[startIndex - startStorage->firstIndex] ||
            !endStorage->markedSlots[endIndex - endStorage->firstIndex])
            return false;

        const uint64_t startTicks = startStorage->mappedTimestamps[startIndex - startStorage->firstIndex];
        const uint64_t endTicks = endStorage->mappedTimestamps[endIndex - endStorage->firstIndex];
        const uint64_t elapsedTicks = endTicks - startTicks;
        const uint64_t frequencyKhz = device->info.clockCrystalFreq;
        const uint64_t wholeMilliseconds = elapsedTicks / frequencyKhz;
        const uint64_t remainingTicks = elapsedTicks % frequencyKhz;

        if (wholeMilliseconds > std::numeric_limits<uint64_t>::max() / NanosecondsPerMillisecond)
            return false;

        const uint64_t wholeNanoseconds = wholeMilliseconds * NanosecondsPerMillisecond;
        const uint64_t fractionalNanoseconds =
            (remainingTicks * NanosecondsPerMillisecond) / frequencyKhz;
        if (wholeNanoseconds > std::numeric_limits<uint64_t>::max() - fractionalNanoseconds)
            return false;

        elapsedNanoseconds = wholeNanoseconds + fractionalNanoseconds;
        return true;
    }
}
