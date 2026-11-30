#pragma once
#include <cstdint>
#include "AmdGpuDevice.hpp"
#include "AmdGpuMemory.hpp"
#include "HashMap.hpp"
#include "Vector.hpp"

namespace GPU
{
    namespace Amd
    {
        enum class QueueType : uint32_t
        {
            Compute,
            Universal,
            Dma
        };

        enum class QueuePriority : uint32_t
        {
            VeryLow,
            Low,
            Normal,
            High,
            Realtime
        };

        struct ContextHandle
        {
            void *handle = nullptr;

            inline bool isValid() const
            {
                return handle != nullptr;
            }
        };

        struct CommandChunk
        {
            uint64_t gpuAddress = 0;
            uint32_t dwordCount = 0;
        };

        struct Fence
        {
            ContextHandle context;
            QueueType type = QueueType::Universal;
            uint32_t ringIndex = 0;
            uint64_t sequence = 0;
        };

        inline constexpr uint64_t secondToNanosecondFactor = 1000ULL * 1000ULL * 1000ULL;

        class CommandBuffer;
        class TimelineSemaphore;

        struct TimelineSemaphorePoint
        {
            TimelineSemaphore *semaphore = nullptr;
            uint64_t value = 0;
        };

        class Queue
        {
        public:
            bool init(Device &device, QueueType type, QueuePriority priority = QueuePriority::Normal, uint32_t ringIndex = 0);
            bool destroy();
            bool submit(uint64_t gpuAddress, uint32_t dwordCount, Buffer *buffer, uint64_t &fenceSequence);
            bool submit(const CommandChunk *chunks, uint32_t chunkCount,
                        Buffer *const *referencedBuffers, uint32_t bufferCount,
                        uint64_t &fenceSequence);
            bool submit(const CommandChunk *chunks, uint32_t chunkCount, uint64_t &fenceSequence);
            bool submit(const CommandBuffer &cmdBuffer, uint64_t &fenceSequence);
            bool submit(const CommandBuffer &cmdBuffer,
                        TimelineSemaphore *waitSemaphore, uint64_t waitValue,
                        TimelineSemaphore *signalSemaphore, uint64_t signalValue,
                        uint64_t &fenceSequence);
            bool submit(const CommandBuffer &cmdBuffer,
                        const TimelineSemaphorePoint *waitPoints, uint32_t waitCount,
                        const TimelineSemaphorePoint *signalPoints, uint32_t signalCount,
                        uint64_t &fenceSequence);
            bool fenceSignaled(uint64_t fenceSequence, bool &signaled);
            bool waitFence(uint64_t fenceSequence, uint64_t timeoutNanoseconds);
            bool waitIdle(uint64_t timeoutNanoseconds = 1ULL * secondToNanosecondFactor);

            bool addResidentBuffers(Buffer *const *buffers, uint32_t count);
            void removeResidentBuffers(Buffer *const *buffers, uint32_t count, bool forceRemove = false);
            bool addResidentBuffer(Buffer *buffer);
            void removeResidentBuffer(Buffer *buffer, bool forceRemove = false);

            Fence getLastSubmittedFence() const
            {
                return Fence{getHandle(), type, ringIndex, lastSubmittedFence};
            }

            static bool waitFences(
                const Fence *fences,
                uint32_t fenceCount,
                bool waitAll,
                uint64_t timeoutNanoseconds,
                uint32_t *firstSignaledIndex = nullptr);

            ContextHandle getHandle() const
            {
                return ContextHandle{contextHandle};
            }

            QueueType getType() const
            {
                return type;
            }

            uint32_t getRingIndex() const
            {
                return ringIndex;
            }

        private:
            bool submitInternal(const CommandChunk *chunks, uint32_t chunkCount,
                                Buffer *const *referencedBuffers, uint32_t bufferCount,
                                const TimelineSemaphorePoint *waitPoints, uint32_t waitCount,
                                const TimelineSemaphorePoint *signalPoints, uint32_t signalCount,
                                uint64_t &fenceSequence);

            Device *device = nullptr;
            void *contextHandle = nullptr;
            QueueType type;
            uint32_t ringIndex = 0;
            uint64_t lastSubmittedFence = 0;

            HashMap<Buffer *, uint32_t> residentBufferMap;
            Vector<uint32_t> cachedResidentKmsHandles;
            bool residencyDirty = true;
        };
    }
}
