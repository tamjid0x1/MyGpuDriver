#include "tests/AMD/AmdGpuCommandBufferTests.hpp"
#include "AMD/AmdGpuCommandBuffer.hpp"
#include "AMD/AmdGpuQueue.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include <cstdio>
#include <cstdint>

namespace GPU::Amd::Tests
{
    static bool testCommandBufferLifecycle(Device &device)
    {
        printf("Test: CommandBuffer Init, Begin, End, and Destroy\n");

        CommandBuffer cmdBuf;
        if (!cmdBuf.init(device, QueueType::Compute, 4096, 0x300000000ULL))
        {
            printf("FAIL: CommandBuffer init failed\n");
            return false;
        }

        if (cmdBuf.isRecording())
        {
            printf("FAIL: CommandBuffer should not be recording after init\n");
            cmdBuf.destroy();
            return false;
        }

        if (!cmdBuf.begin())
        {
            printf("FAIL: CommandBuffer begin failed\n");
            cmdBuf.destroy();
            return false;
        }

        if (!cmdBuf.isRecording())
        {
            printf("FAIL: CommandBuffer should be recording after begin\n");
            cmdBuf.destroy();
            return false;
        }

        // Write 16 NOPs
        if (!cmdBuf.writeNops(16))
        {
            printf("FAIL: Failed to write NOPs\n");
            cmdBuf.destroy();
            return false;
        }

        if (!cmdBuf.end())
        {
            printf("FAIL: CommandBuffer end failed\n");
            cmdBuf.destroy();
            return false;
        }

        if (cmdBuf.isRecording())
        {
            printf("FAIL: CommandBuffer should not be recording after end\n");
            cmdBuf.destroy();
            return false;
        }

        cmdBuf.destroy();
        printf("PASS: CommandBuffer lifecycle successful\n");
        return true;
    }

    static bool testCommandBufferExecutionOnQueue(Device &device)
    {
        printf("Test: CommandBuffer Direct Queue Submission & Fence Wait\n");

        Queue computeQueue;
        if (!computeQueue.init(device, QueueType::Compute, QueuePriority::Normal, 0))
        {
            printf("FAIL: Queue init failed\n");
            return false;
        }

        CommandBuffer cmdBuf;
        if (!cmdBuf.init(device, QueueType::Compute, 4096, 0x300100000ULL))
        {
            printf("FAIL: CommandBuffer init failed\n");
            computeQueue.destroy();
            return false;
        }

        if (!cmdBuf.begin())
        {
            printf("FAIL: CommandBuffer begin failed\n");
            cmdBuf.destroy();
            computeQueue.destroy();
            return false;
        }

        // Write PM4 NOPs
        if (!cmdBuf.writeNops(32))
        {
            printf("FAIL: Failed to write NOPs\n");
            cmdBuf.destroy();
            computeQueue.destroy();
            return false;
        }

        if (!cmdBuf.end())
        {
            printf("FAIL: CommandBuffer end failed\n");
            cmdBuf.destroy();
            computeQueue.destroy();
            return false;
        }

        // Submit the CommandBuffer directly without manual chunk or BO packing!
        uint64_t fence = 0;
        if (!computeQueue.submit(cmdBuf, fence))
        {
            printf("FAIL: Direct CommandBuffer submit failed\n");
            cmdBuf.destroy();
            computeQueue.destroy();
            return false;
        }

        printf("Submitted CommandBuffer: sequence = %llu\n", (unsigned long long)fence);

        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!computeQueue.waitFence(fence, timeoutNs))
        {
            printf("FAIL: Fence wait timed out\n");
            cmdBuf.destroy();
            computeQueue.destroy();
            return false;
        }

        bool signaled = false;
        if (!computeQueue.fenceSignaled(fence, signaled) || !signaled)
        {
            printf("FAIL: Fence query did not report signaled\n");
            cmdBuf.destroy();
            computeQueue.destroy();
            return false;
        }

        printf("PASS: CommandBuffer executed and signaled successfully!\n");

        cmdBuf.destroy();
        computeQueue.destroy();
        return true;
    }

    static bool testReferencedBufferTracking(Device &device)
    {
        printf("Test: Referenced Buffer Auto-Tracking on Submission\n");

        Queue computeQueue;
        if (!computeQueue.init(device, QueueType::Compute, QueuePriority::Normal, 0))
        {
            printf("FAIL: Queue init failed\n");
            return false;
        }

        // Allocate a secondary user buffer
        constexpr uint64_t dataBufferSize = 4096;
        Buffer dataBuffer;
        dataBuffer.init(&device);
        if (!dataBuffer.allocate(dataBufferSize, 4096, BufferDomain::Gtt,
                                 static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                                BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Data buffer allocation failed\n");
            computeQueue.destroy();
            return false;
        }

        CommandBuffer cmdBuf;
        if (!cmdBuf.init(device, QueueType::Compute, 4096, 0x300200000ULL))
        {
            printf("FAIL: CommandBuffer init failed\n");
            dataBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        if (!cmdBuf.begin())
        {
            printf("FAIL: begin failed\n");
            cmdBuf.destroy();
            dataBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Register the external data buffer with the command buffer
        if (!cmdBuf.addReferencedBuffer(&dataBuffer))
        {
            printf("FAIL: addReferencedBuffer failed\n");
            cmdBuf.destroy();
            dataBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        // Write NOPs
        cmdBuf.writeNops(32);
        cmdBuf.end();

        // Submit: the kernel will pin both the command buffer and dataBuffer
        uint64_t fence = 0;
        if (!computeQueue.submit(cmdBuf, fence))
        {
            printf("FAIL: Submit with referenced buffer failed\n");
            cmdBuf.destroy();
            dataBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!computeQueue.waitFence(fence, timeoutNs))
        {
            printf("FAIL: Fence wait failed\n");
            cmdBuf.destroy();
            dataBuffer.destroy();
            computeQueue.destroy();
            return false;
        }

        printf("PASS: Multiple referenced buffers auto-pinned and executed successfully!\n");

        cmdBuf.destroy();
        dataBuffer.destroy();
        computeQueue.destroy();
        return true;
    }

    void runAllCommandBufferTests(Device &device)
    {
        printf("Running command buffer tests\n");

        uint32_t passed = 0;
        uint32_t total = 3;

        if (testCommandBufferLifecycle(device)) passed++;
        if (testCommandBufferExecutionOnQueue(device)) passed++;
        if (testReferencedBufferTracking(device)) passed++;

        printf("%u out of %u command buffer tests passed\n", passed, total);
    }
}
