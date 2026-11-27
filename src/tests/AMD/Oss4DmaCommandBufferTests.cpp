#include "tests/AMD/Oss4DmaCommandBufferTests.hpp"
#include "AMD/Oss4DmaCommandBuffer.hpp"
#include "AMD/AmdGpuQueue.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include <cstdio>
#include <cstdint>

namespace GPU::Amd::Tests
{
    static bool testOss4DmaConstantFill(Device &device)
    {
        printf("Test: OSS4 DMA Constant Fill (Hardware Memset)\n");

        Queue dmaQueue;
        if (!dmaQueue.init(device, QueueType::Dma, QueuePriority::Normal, 0))
        {
            printf("FAIL: Failed to initialize DMA queue\n");
            return false;
        }

        constexpr uint64_t bufferSize = 4096;
        Buffer targetBuffer;
        targetBuffer.init(&device);
        if (!targetBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                   static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                                  BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate target buffer\n");
            dmaQueue.destroy();
            return false;
        }

        constexpr uint64_t targetGpuVa = 0x400000000ULL;
        uint64_t allocatedGpuVa = 0;
        VirtualAddressRangeHandle vaRange;
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, 4096, targetGpuVa,
                                                VirtualAddressRange::None, allocatedGpuVa, vaRange))
        {
            printf("FAIL: Failed to allocate VA range\n");
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        if (!VirtualAddressSpace::map(device, targetBuffer.getHandle(), 0, bufferSize,
                                      allocatedGpuVa, static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable)))
        {
            printf("FAIL: Failed to map VA for target buffer\n");
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        uint32_t *cpuPtr = static_cast<uint32_t *>(targetBuffer.map());
        if (!cpuPtr)
        {
            printf("FAIL: Failed to map target buffer to CPU\n");
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        // Initialize CPU memory with 0
        for (size_t i = 0; i < (bufferSize / sizeof(uint32_t)); i++)
        {
            cpuPtr[i] = 0x0;
        }

        // Record OSS4 DMA Command Buffer
        Oss4DmaCommandBuffer dmaCmdBuf;
        if (!dmaCmdBuf.init(device, 4096, 0x400100000ULL))
        {
            printf("FAIL: Failed to initialize Oss4DmaCommandBuffer\n");
            targetBuffer.unmap();
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        if (!dmaCmdBuf.begin())
        {
            printf("FAIL: Failed to begin command buffer\n");
            dmaCmdBuf.destroy();
            targetBuffer.unmap();
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        dmaCmdBuf.addReferencedBuffer(&targetBuffer);

        constexpr uint32_t fillPattern = 0xCAFEBABE;
        if (!dmaCmdBuf.fillMemory(allocatedGpuVa, fillPattern, bufferSize))
        {
            printf("FAIL: Failed to record fillMemory command\n");
            dmaCmdBuf.destroy();
            targetBuffer.unmap();
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        if (!dmaCmdBuf.end())
        {
            printf("FAIL: Failed to end command buffer\n");
            dmaCmdBuf.destroy();
            targetBuffer.unmap();
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        // Submit to hardware DMA queue
        uint64_t fence = 0;
        if (!dmaQueue.submit(dmaCmdBuf, fence))
        {
            printf("FAIL: Failed to submit to DMA queue\n");
            dmaCmdBuf.destroy();
            targetBuffer.unmap();
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!dmaQueue.waitFence(fence, timeoutNs))
        {
            printf("FAIL: DMA queue fence wait timed out\n");
            dmaCmdBuf.destroy();
            targetBuffer.unmap();
            VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
            VirtualAddressSpace::freeRange(vaRange);
            targetBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        // Verify with CPU read
        const size_t numDwords = bufferSize / sizeof(uint32_t);
        bool verified = true;
        for (size_t i = 0; i < numDwords; i++)
        {
            if (cpuPtr[i] != fillPattern)
            {
                printf("FAIL: Verification failed at dword [%zu]: expected 0x%08X, got 0x%08X\n",
                       i, fillPattern, cpuPtr[i]);
                verified = false;
                break;
            }
        }

        targetBuffer.unmap();
        dmaCmdBuf.destroy();
        VirtualAddressSpace::unmap(device, targetBuffer.getHandle(), 0, bufferSize, allocatedGpuVa);
        VirtualAddressSpace::freeRange(vaRange);
        targetBuffer.destroy();
        dmaQueue.destroy();

        if (!verified)
        {
            return false;
        }

        printf("PASS: OSS4 DMA Constant Fill filled 4096 bytes with 0x%08X!\n", fillPattern);
        return true;
    }

    static bool testOss4DmaLinearCopy(Device &device)
    {
        printf("Test: OSS4 DMA Linear Copy (Hardware Memcpy)\n");

        Queue dmaQueue;
        if (!dmaQueue.init(device, QueueType::Dma, QueuePriority::Normal, 0))
        {
            printf("FAIL: Failed to initialize DMA queue\n");
            return false;
        }

        constexpr uint64_t bufferSize = 4096;

        // Allocate Source Buffer
        Buffer srcBuffer;
        srcBuffer.init(&device);
        if (!srcBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                               BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate src buffer\n");
            dmaQueue.destroy();
            return false;
        }

        // Allocate Destination Buffer
        Buffer dstBuffer;
        dstBuffer.init(&device);
        if (!dstBuffer.allocate(bufferSize, 4096, BufferDomain::Gtt,
                                static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                               BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate dst buffer\n");
            srcBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        // Map GPU VAs
        constexpr uint64_t srcGpuVa = 0x400200000ULL;
        constexpr uint64_t dstGpuVa = 0x400300000ULL;
        uint64_t allocatedSrcVa = 0, allocatedDstVa = 0;
        VirtualAddressRangeHandle srcVaRange, dstVaRange;

        if (!VirtualAddressSpace::allocateRange(device, bufferSize, 4096, srcGpuVa,
                                                VirtualAddressRange::None, allocatedSrcVa, srcVaRange) ||
            !VirtualAddressSpace::allocateRange(device, bufferSize, 4096, dstGpuVa,
                                                VirtualAddressRange::None, allocatedDstVa, dstVaRange))
        {
            printf("FAIL: Failed to allocate VA ranges\n");
            dstBuffer.destroy();
            srcBuffer.destroy();
            dmaQueue.destroy();
            return false;
        }

        VirtualAddressSpace::map(device, srcBuffer.getHandle(), 0, bufferSize, allocatedSrcVa,
                                 static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable));
        VirtualAddressSpace::map(device, dstBuffer.getHandle(), 0, bufferSize, allocatedDstVa,
                                 static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable));

        // CPU maps
        uint32_t *srcCpu = static_cast<uint32_t *>(srcBuffer.map());
        uint32_t *dstCpu = static_cast<uint32_t *>(dstBuffer.map());

        const size_t numDwords = bufferSize / sizeof(uint32_t);
        for (size_t i = 0; i < numDwords; i++)
        {
            srcCpu[i] = 0xA0000000U + static_cast<uint32_t>(i);
            dstCpu[i] = 0x0;
        }

        // Record OSS4 DMA Command Buffer
        Oss4DmaCommandBuffer dmaCmdBuf;
        if (!dmaCmdBuf.init(device, 4096, 0x400400000ULL))
        {
            printf("FAIL: Failed to initialize Oss4DmaCommandBuffer\n");
            return false;
        }

        dmaCmdBuf.begin();
        dmaCmdBuf.addReferencedBuffer(&srcBuffer);
        dmaCmdBuf.addReferencedBuffer(&dstBuffer);

        if (!dmaCmdBuf.copyMemory(allocatedSrcVa, allocatedDstVa, bufferSize))
        {
            printf("FAIL: Failed to record copyMemory command\n");
            return false;
        }

        dmaCmdBuf.end();

        // Submit to hardware DMA queue
        uint64_t fence = 0;
        if (!dmaQueue.submit(dmaCmdBuf, fence))
        {
            printf("FAIL: Failed to submit copy command\n");
            return false;
        }

        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        if (!dmaQueue.waitFence(fence, timeoutNs))
        {
            printf("FAIL: Copy fence wait timed out\n");
            return false;
        }

        // Verify dst matches src
        bool verified = true;
        for (size_t i = 0; i < numDwords; i++)
        {
            uint32_t expected = 0xA0000000U + static_cast<uint32_t>(i);
            if (dstCpu[i] != expected)
            {
                printf("FAIL: Copy verification mismatch at [%zu]: expected 0x%08X, got 0x%08X\n",
                       i, expected, dstCpu[i]);
                verified = false;
                break;
            }
        }

        srcBuffer.unmap();
        dstBuffer.unmap();
        dmaCmdBuf.destroy();
        VirtualAddressSpace::unmap(device, srcBuffer.getHandle(), 0, bufferSize, allocatedSrcVa);
        VirtualAddressSpace::unmap(device, dstBuffer.getHandle(), 0, bufferSize, allocatedDstVa);
        VirtualAddressSpace::freeRange(srcVaRange);
        VirtualAddressSpace::freeRange(dstVaRange);
        srcBuffer.destroy();
        dstBuffer.destroy();
        dmaQueue.destroy();

        if (!verified)
        {
            return false;
        }

        printf("PASS: OSS4 DMA Linear Copy accurately blitted 4096 bytes via hardware!\n");
        return true;
    }

    void runAllOss4DmaCommandBufferTests(Device &device)
    {
        printf("Running OSS4 DMA command buffer tests\n");

        uint32_t passed = 0;
        uint32_t total = 2;

        if (testOss4DmaConstantFill(device)) passed++;
        if (testOss4DmaLinearCopy(device)) passed++;

        printf("%u out of %u OSS4 DMA command buffer tests passed\n\n", passed, total);
    }
}
