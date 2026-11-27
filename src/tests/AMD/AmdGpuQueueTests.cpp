#include "tests/AMD/AmdGpuQueueTests.hpp"
#include "AMD/AmdGpuQueue.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include <cstdio>
#include <cstdint>

namespace GPU::Amd::Tests
{
    // Header-only Type-3 NOP pad packet (matches Mesa / radv / VegaCs)
    static constexpr uint32_t PKT3_NOP_PAD = 0xffff1000u;

    static bool testQueueInitAndDestroy(Device &device)
    {
        printf("Test: Queue Init and Destroy\n");

        Queue computeQueue;
        if (!computeQueue.init(device, QueueType::Compute, QueuePriority::Normal, 0))
        {
            printf("FAIL: Failed to initialize compute queue\n");
            return false;
        }

        if (!computeQueue.getHandle().isValid())
        {
            printf("FAIL: Context handle is invalid\n");
            computeQueue.destroy();
            return false;
        }

        if (!computeQueue.destroy())
        {
            printf("FAIL: Failed to destroy compute queue\n");
            return false;
        }

        printf("PASS: Queue init and destroy successful\n");
        return true;
    }

    static bool testSingleSubmissionAndFenceWait(Device &device)
    {
        printf("Test: Single Chunk Submission and Fence Wait\n");

        Queue computeQueue;
        if (!computeQueue.init(device, QueueType::Compute, QueuePriority::Normal, 0))
        {
            printf("FAIL: Failed to initialize compute queue\n");
            return false;
        }

        // Allocate a small command buffer (1 page / 4096 bytes)
        constexpr uint64_t bufferSize = 4096;
        Buffer cmdBuffer;
        cmdBuffer.init(&device);
        if (!cmdBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                               BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate command buffer\n");
            computeQueue.destroy();
            return false;
        }

        // Map GPU virtual address
        constexpr uint64_t desiredGpuVa = 0x200000000ULL;
        uint64_t allocatedGpuVa = 0;
        VirtualAddressRangeHandle vaRange;
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, 4096, desiredGpuVa,
                                                VirtualAddressRange::None, allocatedGpuVa, vaRange))
        {
            printf("FAIL: Failed to allocate VA range for command buffer\n");
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        if (!VirtualAddressSpace::map(device, cmdBuffer.getHandle(), 0, bufferSize,
                                      allocatedGpuVa, static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable | BufferMapFlags::MapExecutable)))
        {
            printf("FAIL: Failed to map VA for command buffer\n");
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Fill command buffer: one NOP covering exactly sizeAlignDwords dwords.
        // The IB size must be a multiple of sizeAlignmentDwords (32 dwords = 128 bytes here).
        // We write a single Type-3 NOP packet spanning all 32 dwords so the CP sees
        // only valid PM4 and doesn't hang on garbage bytes.
        const uint32_t sizeAlignDwords = static_cast<uint32_t>(
            device.info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords);
        const uint32_t nopDwords = (sizeAlignDwords > 0) ? sizeAlignDwords : 32;

        uint32_t *dwPtr = static_cast<uint32_t *>(cmdBuffer.map());
        if (!dwPtr)
        {
            printf("FAIL: Failed to CPU map command buffer\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        for (uint32_t i = 0; i < nopDwords; i++)
        {
            dwPtr[i] = PKT3_NOP_PAD;
        }

        cmdBuffer.unmap();

        // Submit to compute queue — pass buffer explicitly to pin
        uint64_t fenceSequence = 0;
        if (!computeQueue.submit(allocatedGpuVa, nopDwords, &cmdBuffer, fenceSequence))
        {
            printf("FAIL: Command submission failed\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        printf("Submitted IB: sequence = %llu\n", (unsigned long long)fenceSequence);

        // Wait on fence (1 second timeout)
        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!computeQueue.waitFence(fenceSequence, timeoutNs))
        {
            printf("FAIL: Fence wait timed out or failed\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        bool isSignaled = false;
        if (!computeQueue.fenceSignaled(fenceSequence, isSignaled) || !isSignaled)
        {
            printf("FAIL: Fence query did not report signaled\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        printf("PASS: Fence signaled and verified!\n");

        VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
        VirtualAddressSpace::freeRange(vaRange);
        cmdBuffer.destroy();
        computeQueue.destroy();
        return true;
    }

    static bool testMultiChunkSubmission(Device &device)
    {
        printf("Test: Multi-Chunk Submission (Batching)\n");

        Queue computeQueue;
        if (!computeQueue.init(device, QueueType::Compute, QueuePriority::Normal, 0))
        {
            printf("FAIL: Failed to initialize compute queue\n");
            return false;
        }

        constexpr uint64_t bufferSize = 8192;
        Buffer cmdBuffer;
        cmdBuffer.init(&device);
        if (!cmdBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                               BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate command buffer\n");
            computeQueue.destroy();
            return false;
        }

        constexpr uint64_t desiredGpuVa = 0x200100000ULL;
        uint64_t allocatedGpuVa = 0;
        VirtualAddressRangeHandle vaRange;
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, 4096, desiredGpuVa,
                                                VirtualAddressRange::None, allocatedGpuVa, vaRange))
        {
            printf("FAIL: Failed to allocate VA range\n");
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        if (!VirtualAddressSpace::map(device, cmdBuffer.getHandle(), 0, bufferSize,
                                      allocatedGpuVa, static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable | BufferMapFlags::MapExecutable)))
        {
            printf("FAIL: Failed to map VA\n");
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        uint32_t *dwPtr = static_cast<uint32_t *>(cmdBuffer.map());
        if (!dwPtr)
        {
            printf("FAIL: Failed to map CPU\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Two chunks: chunk 0 at offset 0, chunk 1 at offset 4096
        // Each chunk must be sizeAlignmentDwords (32 dwords = 128 bytes) aligned.
        const uint32_t chunkDwords = static_cast<uint32_t>(
            device.info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords > 0
                ? device.info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords
                : 32);
        uint32_t *chunk0 = dwPtr;
        for (uint32_t i = 0; i < chunkDwords; i++)
            chunk0[i] = PKT3_NOP_PAD;

        uint32_t *chunk1 = dwPtr + (4096 / sizeof(uint32_t));
        for (uint32_t i = 0; i < chunkDwords; i++)
            chunk1[i] = PKT3_NOP_PAD;

        cmdBuffer.unmap();

        CommandChunk chunks[2] = {
            {allocatedGpuVa, chunkDwords},
            {allocatedGpuVa + 4096, chunkDwords}};

        Buffer *buffersToPin[1] = {&cmdBuffer};
        uint64_t fenceSequence = 0;
        if (!computeQueue.submit(chunks, 2, buffersToPin, 1, fenceSequence))
        {
            printf("FAIL: Multi-chunk submission failed\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        if (!computeQueue.waitIdle())
        {
            printf("FAIL: waitIdle failed after multi-chunk submit\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        printf("PASS: Multi-chunk submission and waitIdle successful!\n");

        VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
        VirtualAddressSpace::freeRange(vaRange);
        cmdBuffer.destroy();
        computeQueue.destroy();
        return true;
    }

    static bool testMultiFenceWait(Device &device)
    {
        printf("Test: Multi-Fence Synchronization\n");

        Queue computeQueue0;
        Queue computeQueue1;

        if (!computeQueue0.init(device, QueueType::Compute, QueuePriority::Normal, 0) ||
            !computeQueue1.init(device, QueueType::Compute, QueuePriority::Normal, 1))
        {
            printf("FAIL: Failed to initialize two compute queues\n");
            computeQueue0.destroy();
            computeQueue1.destroy();
            return false;
        }

        constexpr uint64_t bufferSize = 4096;
        Buffer cmdBuffer;
        cmdBuffer.init(&device);
        if (!cmdBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                               BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            computeQueue0.destroy();
            computeQueue1.destroy();
            return false;
        }

        constexpr uint64_t desiredGpuVa = 0x200200000ULL;
        uint64_t allocatedGpuVa = 0;
        VirtualAddressRangeHandle vaRange;
        VirtualAddressSpace::allocateRange(device, bufferSize, 4096, desiredGpuVa,
                                           VirtualAddressRange::None, allocatedGpuVa, vaRange);
        VirtualAddressSpace::map(device, cmdBuffer.getHandle(), 0, bufferSize,
                                 allocatedGpuVa, static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable | BufferMapFlags::MapExecutable));

        uint32_t *dw = static_cast<uint32_t *>(cmdBuffer.map());
        const uint32_t nopDwords = static_cast<uint32_t>(
            device.info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords > 0
                ? device.info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords
                : 32);
        for (uint32_t i = 0; i < nopDwords; i++)
            dw[i] = PKT3_NOP_PAD;
        cmdBuffer.unmap();

        uint64_t seq0 = 0;
        uint64_t seq1 = 0;
        CommandChunk submitChunk0 = {allocatedGpuVa, nopDwords};
        CommandChunk submitChunk1 = {allocatedGpuVa, nopDwords};
        Buffer *pinList[1] = {&cmdBuffer};
        if (!computeQueue0.submit(&submitChunk0, 1, pinList, 1, seq0) ||
            !computeQueue1.submit(&submitChunk1, 1, pinList, 1, seq1))
        {
            printf("FAIL: Submissions across two queues failed\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue0.destroy();
            computeQueue1.destroy();
            return false;
        }

        Fence fences[2] = {
            computeQueue0.getLastSubmittedFence(),
            computeQueue1.getLastSubmittedFence()};

        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!Queue::waitFences(fences, 2, true, timeoutNs))
        {
            printf("FAIL: Multi-fence waitAll failed\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue0.destroy();
            computeQueue1.destroy();
            return false;
        }

        printf("PASS: Multi-fence waitAll successfully synchronized both queues!\n");

        VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
        VirtualAddressSpace::freeRange(vaRange);
        cmdBuffer.destroy();
        computeQueue0.destroy();
        computeQueue1.destroy();
        return true;
    }

    static bool testQueueMemoryResidencyTracking(Device &device)
    {
        printf("Test: Queue Global Memory Residency Tracking (PAL-style)\n");

        Queue computeQueue;
        if (!computeQueue.init(device, QueueType::Compute, QueuePriority::Normal, 0))
        {
            printf("FAIL: Failed to initialize compute queue\n");
            return false;
        }

        constexpr uint64_t bufferSize = 4096;
        Buffer cmdBuffer;
        cmdBuffer.init(&device);
        if (!cmdBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                               BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate command buffer\n");
            computeQueue.destroy();
            return false;
        }

        constexpr uint64_t desiredGpuVa = 0x200300000ULL;
        uint64_t allocatedGpuVa = 0;
        VirtualAddressRangeHandle vaRange;
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, 4096, desiredGpuVa,
                                                VirtualAddressRange::None, allocatedGpuVa, vaRange))
        {
            printf("FAIL: Failed to allocate VA range\n");
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        if (!VirtualAddressSpace::map(device, cmdBuffer.getHandle(), 0, bufferSize,
                                      allocatedGpuVa, static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable | BufferMapFlags::MapExecutable)))
        {
            printf("FAIL: Failed to map VA\n");
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        const uint32_t sizeAlignDwords = static_cast<uint32_t>(
            device.info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords);
        const uint32_t nopDwords = (sizeAlignDwords > 0) ? sizeAlignDwords : 32;

        uint32_t *dwPtr = static_cast<uint32_t *>(cmdBuffer.map());
        if (!dwPtr)
        {
            printf("FAIL: Failed to map command buffer\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        uint32_t header = (3U << 30) | (((nopDwords - 2) & 0x3FFFU) << 16) | (0x10U << 8);
        dwPtr[0] = header;
        for (uint32_t i = 1; i < nopDwords; i++)
        {
            dwPtr[i] = 0;
        }
        cmdBuffer.unmap();

        // Register the buffer as resident on the queue with ref counting
        if (!computeQueue.addResidentBuffer(&cmdBuffer))
        {
            printf("FAIL: Failed to add resident buffer to queue\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Increment ref count again (simulating multiple subsystems referencing the same buffer)
        if (!computeQueue.addResidentBuffer(&cmdBuffer))
        {
            printf("FAIL: Failed to increment resident buffer ref count\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Decrement once (refcount goes from 2 -> 1, still resident)
        computeQueue.removeResidentBuffer(&cmdBuffer);

        // Submit chunk with NO per-submit buffer list: Queue must submit it from its resident cache!
        CommandChunk chunk = {allocatedGpuVa, nopDwords};
        uint64_t fence = 0;
        if (!computeQueue.submit(&chunk, 1, fence))
        {
            printf("FAIL: Failed to submit using resident buffer cache\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!computeQueue.waitFence(fence, timeoutNs))
        {
            printf("FAIL: Fence wait timed out for resident buffer submission\n");
            VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            cmdBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Now remove the remaining reference (refcount becomes 0, evicted from residency)
        computeQueue.removeResidentBuffer(&cmdBuffer);

        printf("PASS: Queue memory residency tracking succeeded!\n");

        VirtualAddressSpace::unmap(device, cmdBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
        VirtualAddressSpace::freeRange(vaRange);
        cmdBuffer.destroy();
        computeQueue.destroy();
        return true;
    }

    void runAllQueueTests(Device &device)
    {
        printf("Running queue tests\n");

        uint32_t passed = 0;
        uint32_t total = 5;

        if (testQueueInitAndDestroy(device))
            passed++;
        if (testSingleSubmissionAndFenceWait(device))
            passed++;
        if (testMultiChunkSubmission(device))
            passed++;
        if (testMultiFenceWait(device))
            passed++;
        if (testQueueMemoryResidencyTracking(device))
            passed++;

        printf("%u out of %u queue tests passed\n", passed, total);
    }
}
