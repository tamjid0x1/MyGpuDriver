#pragma once
#include <cstdint>
#include "AmdGpuDevice.hpp"
#include "AmdGpuMemory.hpp"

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
            Buffer  *buffer     = nullptr; // must be set so the kernel can pin the BO
        };

        struct Fence
        {
            ContextHandle context;
            QueueType type = QueueType::Universal;
            uint32_t ringIndex = 0;
            uint64_t sequence = 0;
        };

        inline constexpr uint64_t secondToNanosecondFactor = 1000ULL * 1000ULL * 1000ULL;

        class Queue
        {
        public:
            bool init(Device &device, QueueType type, QueuePriority priority = QueuePriority::Normal, uint32_t ringIndex = 0);
            bool destroy();
            bool submit(uint64_t gpuAddress, uint32_t dwordCount, uint64_t &fenceSequence);
            bool submit(const CommandChunk *chunks, uint32_t chunkCount, uint64_t &fenceSequence);
            bool fenceSignaled(uint64_t fenceSequence, bool &signaled);
            bool waitFence(uint64_t fenceSequence, uint64_t timeoutNanoseconds);
            bool waitIdle(uint64_t timeoutNanoseconds = 1ULL * secondToNanosecondFactor);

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
            Device *device = nullptr;
            void *contextHandle = nullptr;
            QueueType type;
            uint32_t ringIndex = 0;
            uint64_t lastSubmittedFence = 0;
        };
    }
}