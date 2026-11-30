#include "tests/AMD/AmdGpuSdmaTests.hpp"
#include "AMD/AmdGpuCommandBuffer.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include "AMD/AmdGpuQueue.hpp"
#include "AMD/AmdGpuTimer.hpp"
#include "AMD/SDMA/SdmaCommandBuffer.hpp"
#include <cstdio>
#include <cstdint>
#include <immintrin.h>

namespace GPU::Amd::Tests
{
    static bool testSdmaCopy(GPU::Amd::Device &device)
    {
        constexpr uint64_t bufferSize = 1 * 1024 * 1024;
        constexpr uint64_t copySize = 1 * 1024 * 1024;
        constexpr uint32_t bufferAlignment = 4096;
        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;

        printf("SDMA linear buffer copy test\n");

        GPU::Amd::Queue sdmaQueue;
        if (!sdmaQueue.init(device, QueueType::Dma))
        {
            printf("Sdma queue init failed\n");
            return false;
        }

        CommandBuffer commandBuffer;
        if (!commandBuffer.init(device, QueueType::Dma))
        {
            printf("CommandBuffer init failed\n");
            sdmaQueue.destroy();
            return false;
        }

        Buffer sourceBuffer;
        sourceBuffer.init(&device);
        Buffer destinationBuffer;
        destinationBuffer.init(&device);
        GpuTimer timer;

        uint64_t sourceGpuAddress = 0;
        uint64_t destinationGpuAddress = 0;
        VirtualAddressRangeHandle sourceVaRange = {};
        VirtualAddressRangeHandle destinationVaRange = {};
        bool sourceVaMapped = false;
        bool destinationVaMapped = false;

        auto cleanup = [&]()
        {
            commandBuffer.destroy();
            timer.destroy();
            sdmaQueue.destroy();

            if (sourceVaMapped)
            {
                VirtualAddressSpace::unmap(device, sourceBuffer.getHandle(), 0, bufferSize, sourceGpuAddress);
            }
            if (destinationVaMapped)
            {
                VirtualAddressSpace::unmap(device, destinationBuffer.getHandle(), 0, bufferSize, destinationGpuAddress);
            }
            if (sourceVaRange.isValid())
            {
                VirtualAddressSpace::freeRange(sourceVaRange);
            }
            if (destinationVaRange.isValid())
            {
                VirtualAddressSpace::freeRange(destinationVaRange);
            }

            sourceBuffer.destroy();
            destinationBuffer.destroy();
        };

        auto fail = [&](const char *message)
        {
            printf("SDMA copy failed: %s\n", message);
            cleanup();
            return false;
        };

        const BufferAccessFlags cpuAccess = static_cast<BufferAccessFlags>(
            BufferAccessFlags::CpuAccessRequired |
            BufferAccessFlags::CpuUncachedSpeculativeWriteCombining);
        if (!sourceBuffer.allocate(bufferSize, bufferAlignment, BufferDomain::Gtt, cpuAccess))
        {
            return fail("source buffer allocation");
        }
        if (!destinationBuffer.allocate(bufferSize, bufferAlignment, BufferDomain::Gtt, cpuAccess))
        {
            return fail("destination buffer allocation");
        }
        if (!timer.init(device))
        {
            return fail("GPU timer initialization");
        }

        if (!VirtualAddressSpace::allocateRange(device, bufferSize, bufferAlignment, 0,
                                                VirtualAddressRange::None,
                                                sourceGpuAddress, sourceVaRange))
        {
            return fail("source GPU VA allocation");
        }
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, bufferAlignment, 0,
                                                VirtualAddressRange::None,
                                                destinationGpuAddress, destinationVaRange))
        {
            return fail("destination GPU VA allocation");
        }

        if (!VirtualAddressSpace::map(device, sourceBuffer.getHandle(), 0, bufferSize,
                                      sourceGpuAddress, BufferMapFlags::MapReadable))
        {
            return fail("source GPU VA mapping");
        }
        sourceVaMapped = true;

        if (!VirtualAddressSpace::map(device, destinationBuffer.getHandle(), 0, bufferSize,
                                      destinationGpuAddress, BufferMapFlags::MapWritable))
        {
            return fail("destination GPU VA mapping");
        }
        destinationVaMapped = true;

        auto *sourceCpuAddress = static_cast<uint32_t *>(sourceBuffer.map());
        auto *destinationCpuAddress = static_cast<uint32_t *>(destinationBuffer.map());
        if (sourceCpuAddress == nullptr || destinationCpuAddress == nullptr)
        {
            return fail("CPU mapping");
        }

        const uint32_t copyDwordCount = static_cast<uint32_t>(copySize / sizeof(uint32_t));
        for (uint32_t i = 0; i < copyDwordCount; ++i)
        {
            sourceCpuAddress[i] = 0x51d00000u ^ (i * 0x9e3779b9u);
            destinationCpuAddress[i] = 0;
        }
        _mm_sfence();

        if (!commandBuffer.begin())
        {
            return fail("command buffer begin");
        }
        if (!commandBuffer.addReferencedBuffer(&sourceBuffer) ||
            !commandBuffer.addReferencedBuffer(&destinationBuffer))
        {
            return fail("referenced buffer tracking");
        }
        if (!timer.mark(commandBuffer, 0))
        {
            return fail("start timestamp packet");
        }
        if (!Sdma::CopyMemory(device, commandBuffer,
                                   sourceGpuAddress, destinationGpuAddress, copySize))
        {
            return fail("copy packet encoding");
        }
        if (!timer.mark(commandBuffer, 1))
        {
            return fail("end timestamp packet");
        }
        if (!commandBuffer.end())
        {
            return fail("command buffer end");
        }

        uint64_t fence = 0;
        if (!sdmaQueue.submit(commandBuffer, fence))
        {
            return fail("queue submit");
        }

        if (!sdmaQueue.waitFence(fence, timeoutNs))
        {
            sdmaQueue.waitIdle(timeoutNs);
            return fail("fence wait");
        }

        uint64_t elapsedNanoseconds = 0;
        if (!timer.calculateElapsedNanoseconds(0, 1, elapsedNanoseconds))
        {
            return fail("timestamp calculation");
        }

        for (uint32_t i = 0; i < copyDwordCount; ++i)
        {
            const uint32_t expected = 0x51d00000u ^ (i * 0x9e3779b9u);
            if (destinationCpuAddress[i] != expected)
            {
                printf("SDMA copy failed: data mismatch at DWORD %u (got 0x%08x, expected 0x%08x)\n",
                       i, destinationCpuAddress[i], expected);
                cleanup();
                return false;
            }
        }

        cleanup();
        printf("SDMA linear buffer copy passed (%llu bytes, %llu ns)\n",
               (unsigned long long)copySize,
               (unsigned long long)elapsedNanoseconds);
        return true;
    }

    static bool testSdmaFill(GPU::Amd::Device &device)
    {
        constexpr uint64_t bufferSize = 4096;
        constexpr uint64_t fillSize = 256;
        constexpr uint32_t bufferAlignment = 4096;
        constexpr uint32_t fillValue = 0xa5c39e71u;
        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;

        printf("SDMA constant fill test\n");

        Queue sdmaQueue;
        if (!sdmaQueue.init(device, QueueType::Dma))
        {
            printf("SDMA fill queue init failed\n");
            return false;
        }

        CommandBuffer commandBuffer;
        if (!commandBuffer.init(device, QueueType::Dma))
        {
            printf("SDMA fill command buffer init failed\n");
            sdmaQueue.destroy();
            return false;
        }

        Buffer buffer;
        buffer.init(&device);

        uint64_t gpuAddress = 0;
        VirtualAddressRangeHandle vaRange = {};
        bool vaMapped = false;

        auto cleanup = [&]()
        {
            commandBuffer.destroy();
            sdmaQueue.destroy();

            if (vaMapped)
            {
                VirtualAddressSpace::unmap(device, buffer.getHandle(), 0, bufferSize, gpuAddress);
            }
            if (vaRange.isValid())
            {
                VirtualAddressSpace::freeRange(vaRange);
            }
            buffer.destroy();
        };

        auto fail = [&](const char *message)
        {
            printf("SDMA fill failed: %s\n", message);
            cleanup();
            return false;
        };

        const BufferAccessFlags cpuAccess = static_cast<BufferAccessFlags>(
            BufferAccessFlags::CpuAccessRequired |
            BufferAccessFlags::CpuUncachedSpeculativeWriteCombining);
        if (!buffer.allocate(bufferSize, bufferAlignment, BufferDomain::Gtt, cpuAccess))
        {
            return fail("buffer allocation");
        }

        if (!VirtualAddressSpace::allocateRange(device, bufferSize, bufferAlignment, 0,
                                                VirtualAddressRange::None, gpuAddress, vaRange))
        {
            return fail("GPU VA allocation");
        }
        if (!VirtualAddressSpace::map(device, buffer.getHandle(), 0, bufferSize,
                                      gpuAddress, BufferMapFlags::MapWritable))
        {
            return fail("GPU VA mapping");
        }
        vaMapped = true;

        auto *cpuAddress = static_cast<uint32_t *>(buffer.map());
        if (cpuAddress == nullptr)
        {
            return fail("CPU mapping");
        }

        const uint32_t fillDwordCount = static_cast<uint32_t>(fillSize / sizeof(uint32_t));
        for (uint32_t i = 0; i < fillDwordCount; ++i)
        {
            cpuAddress[i] = 0;
        }

        if (!commandBuffer.begin())
        {
            return fail("command buffer begin");
        }
        if (!commandBuffer.addReferencedBuffer(&buffer))
        {
            return fail("referenced buffer tracking");
        }
        if (!Sdma::FillMemory(device, commandBuffer, gpuAddress, fillSize, fillValue))
        {
            return fail("constant-fill packet encoding");
        }
        if (!commandBuffer.end())
        {
            return fail("command buffer end");
        }

        uint64_t fence = 0;
        if (!sdmaQueue.submit(commandBuffer, fence))
        {
            return fail("queue submit");
        }
        if (!sdmaQueue.waitFence(fence, timeoutNs))
        {
            sdmaQueue.waitIdle(timeoutNs);
            return fail("fence wait");
        }

        for (uint32_t i = 0; i < fillDwordCount; ++i)
        {
            if (cpuAddress[i] != fillValue)
            {
                printf("SDMA fill failed: data mismatch at DWORD %u (got 0x%08x, expected 0x%08x)\n",
                       i, cpuAddress[i], fillValue);
                cleanup();
                return false;
            }
        }

        cleanup();
        printf("SDMA constant fill passed (%llu bytes)\n", (unsigned long long)fillSize);
        return true;
    }

    static bool testSdmaWriteData(GPU::Amd::Device &device)
    {
        using namespace GPU::Amd;

        constexpr uint64_t bufferSize = 4096;
        constexpr uint32_t bufferAlignment = 4096;
        constexpr uint32_t payloadDwordCount = 4;
        constexpr uint64_t timeoutNs = 1000ULL * 1000ULL * 1000ULL;
        constexpr uint32_t payload[payloadDwordCount] = {
            0x13579bdfu,
            0x2468ace0u,
            0xa5c39e71u,
            0xdeadbeefu,
        };

        printf("SDMA WRITE packet test\n");

        Queue sdmaQueue;
        if (!sdmaQueue.init(device, QueueType::Dma))
        {
            printf("SDMA WRITE queue init failed\n");
            return false;
        }

        CommandBuffer commandBuffer;
        if (!commandBuffer.init(device, QueueType::Dma))
        {
            printf("SDMA WRITE command buffer init failed\n");
            sdmaQueue.destroy();
            return false;
        }

        Buffer buffer;
        buffer.init(&device);

        uint64_t gpuAddress = 0;
        VirtualAddressRangeHandle vaRange = {};
        bool vaMapped = false;

        auto cleanup = [&]()
        {
            commandBuffer.destroy();
            sdmaQueue.destroy();

            if (vaMapped)
            {
                VirtualAddressSpace::unmap(device, buffer.getHandle(), 0, bufferSize, gpuAddress);
            }
            if (vaRange.isValid())
            {
                VirtualAddressSpace::freeRange(vaRange);
            }
            buffer.destroy();
        };

        auto fail = [&](const char *message)
        {
            printf("SDMA WRITE failed: %s\n", message);
            cleanup();
            return false;
        };

        const BufferAccessFlags cpuAccess = static_cast<BufferAccessFlags>(
            BufferAccessFlags::CpuAccessRequired |
            BufferAccessFlags::CpuUncachedSpeculativeWriteCombining);
        if (!buffer.allocate(bufferSize, bufferAlignment, BufferDomain::Gtt, cpuAccess))
        {
            return fail("buffer allocation");
        }
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, bufferAlignment, 0,
                                                VirtualAddressRange::None, gpuAddress, vaRange))
        {
            return fail("GPU VA allocation");
        }
        if (!VirtualAddressSpace::map(device, buffer.getHandle(), 0, bufferSize,
                                      gpuAddress, BufferMapFlags::MapWritable))
        {
            return fail("GPU VA mapping");
        }
        vaMapped = true;

        auto *cpuAddress = static_cast<uint32_t *>(buffer.map());
        if (cpuAddress == nullptr)
        {
            return fail("CPU mapping");
        }
        for (uint32_t i = 0; i < payloadDwordCount; ++i)
        {
            cpuAddress[i] = 0;
        }

        if (!commandBuffer.begin())
        {
            return fail("command buffer begin");
        }
        if (!commandBuffer.addReferencedBuffer(&buffer))
        {
            return fail("referenced buffer tracking");
        }
        if (!Sdma::WriteData(commandBuffer, gpuAddress, payload, payloadDwordCount))
        {
            return fail("WRITE packet encoding");
        }
        if (!commandBuffer.end())
        {
            return fail("command buffer end");
        }

        uint64_t fence = 0;
        if (!sdmaQueue.submit(commandBuffer, fence))
        {
            return fail("queue submit");
        }
        if (!sdmaQueue.waitFence(fence, timeoutNs))
        {
            sdmaQueue.waitIdle(timeoutNs);
            return fail("fence wait");
        }

        for (uint32_t i = 0; i < payloadDwordCount; ++i)
        {
            if (cpuAddress[i] != payload[i])
            {
                printf("SDMA WRITE failed: mismatch at DWORD %u (got 0x%08x, expected 0x%08x)\n",
                       i, cpuAddress[i], payload[i]);
                cleanup();
                return false;
            }
        }

        cleanup();
        printf("SDMA WRITE packet passed (%u DWORDs)\n", payloadDwordCount);
        return true;
    }

    static bool testSdmaWaitMem(Device &device)
    {
        using namespace GPU::Amd;

        constexpr uint64_t bufferSize = 4096;
        constexpr uint32_t bufferAlignment = 4096;
        constexpr uint32_t waitOperationEqual = 3;
        constexpr uint32_t signalValue = 1;
        constexpr uint32_t signalMask = 0xffffffffu;
        constexpr uint32_t resultValue = 0xfeedfaceu;
        constexpr uint64_t resultOffset = sizeof(uint32_t);
        constexpr uint64_t timeoutNs = 2ULL * 1000ULL * 1000ULL * 1000ULL;

        printf("SDMA POLL_REGMEM wait test\n");

        Queue sdmaQueue;
        if (!sdmaQueue.init(device, QueueType::Dma))
        {
            printf("SDMA wait queue init failed\n");
            return false;
        }

        CommandBuffer commandBuffer;
        if (!commandBuffer.init(device, QueueType::Dma))
        {
            printf("SDMA wait command buffer init failed\n");
            sdmaQueue.destroy();
            return false;
        }

        Buffer buffer;
        buffer.init(&device);

        uint64_t gpuAddress = 0;
        VirtualAddressRangeHandle vaRange = {};
        bool vaMapped = false;

        auto cleanup = [&]()
        {
            commandBuffer.destroy();
            sdmaQueue.destroy();

            if (vaMapped)
            {
                VirtualAddressSpace::unmap(device, buffer.getHandle(), 0, bufferSize, gpuAddress);
            }
            if (vaRange.isValid())
            {
                VirtualAddressSpace::freeRange(vaRange);
            }
            buffer.destroy();
        };

        auto fail = [&](const char *message)
        {
            printf("SDMA wait failed: %s\n", message);
            cleanup();
            return false;
        };

        const BufferAccessFlags cpuAccess = static_cast<BufferAccessFlags>(
            BufferAccessFlags::CpuAccessRequired |
            BufferAccessFlags::CpuUncachedSpeculativeWriteCombining);
        if (!buffer.allocate(bufferSize, bufferAlignment, BufferDomain::Gtt, cpuAccess))
        {
            return fail("buffer allocation");
        }
        if (!VirtualAddressSpace::allocateRange(device, bufferSize, bufferAlignment, 0,
                                                VirtualAddressRange::None, gpuAddress, vaRange))
        {
            return fail("GPU VA allocation");
        }
        if (!VirtualAddressSpace::map(device, buffer.getHandle(), 0, bufferSize,
                                      gpuAddress,
                                      static_cast<BufferMapFlags>(BufferMapFlags::MapReadable |
                                                                  BufferMapFlags::MapWritable)))
        {
            return fail("GPU VA mapping");
        }
        vaMapped = true;

        auto *cpuAddress = static_cast<uint32_t *>(buffer.map());
        if (cpuAddress == nullptr)
        {
            return fail("CPU mapping");
        }

        cpuAddress[0] = 0;
        cpuAddress[1] = 0;
        _mm_sfence();

        if (!commandBuffer.begin())
        {
            return fail("command buffer begin");
        }
        if (!commandBuffer.addReferencedBuffer(&buffer))
        {
            return fail("referenced buffer tracking");
        }
        if (!Sdma::WriteData(commandBuffer, gpuAddress, &signalValue, 1))
        {
            return fail("semaphore WRITE packet encoding");
        }
        if (!Sdma::EmitWaitMem(commandBuffer, waitOperationEqual, gpuAddress,
                               signalValue, signalMask))
        {
            return fail("POLL_REGMEM packet encoding");
        }
        if (!Sdma::WriteData(commandBuffer, gpuAddress + resultOffset, &resultValue, 1))
        {
            return fail("WRITE packet encoding");
        }
        if (!commandBuffer.end())
        {
            return fail("command buffer end");
        }

        uint64_t fence = 0;
        if (!sdmaQueue.submit(commandBuffer, fence))
        {
            return fail("queue submit");
        }

        if (!sdmaQueue.waitFence(fence, timeoutNs))
        {
            // The CPU fence timeout does not cancel an SDMA poll. Leave the buffer
            // and queue alive so cleanup cannot unmap memory still used by the GPU.
            printf("SDMA wait timed out; resources left alive until process exit\n");
            return false;
        }

        if (cpuAddress[1] != resultValue)
        {
            printf("SDMA wait failed: following WRITE produced 0x%08x, expected 0x%08x\n",
                   cpuAddress[1], resultValue);
            cleanup();
            return false;
        }

        cleanup();
        printf("SDMA POLL_REGMEM wait passed\n");
        return true;
    }

    void runAllSdmaTests(Device &device)
    {
        printf("Running SDMA tests\n");

        uint32_t passed = 0;
        constexpr uint32_t total = 4;

        if (testSdmaCopy(device))
        {
            passed++;
        }
        if (testSdmaFill(device))
        {
            passed++;
        }
        if (testSdmaWriteData(device))
        {
            passed++;
        }
        if (testSdmaWaitMem(device))
        {
            passed++;
        }
        printf("%u out of %u SDMA tests passed\n", passed, total);
    }
}
