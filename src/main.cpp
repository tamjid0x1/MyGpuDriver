#include <cstdio>
#include <cstdint>
#include "GPU/PhysicalDevice.hpp"
#include "AMD/AmdGpuDevice.hpp"
#include "tests/AMD/AmdGpuMemoryTests.hpp"
#include "tests/AMD/AmdGpuQueueTests.hpp"
#include "tests/AMD/AmdGpuCommandBufferTests.hpp"
#include "tests/HashMapTests.hpp"
#include "AMD/AmdGpuCommandBuffer.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include "AMD/SDMA/SdmaCommandBuffer.hpp"

bool runSdmaQueueTest(GPU::Amd::Device &device)
{
    using namespace GPU::Amd;

    constexpr uint64_t bufferSize = 4096;
    constexpr uint64_t copySize = 256;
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

    uint64_t sourceGpuAddress = 0;
    uint64_t destinationGpuAddress = 0;
    VirtualAddressRangeHandle sourceVaRange = {};
    VirtualAddressRangeHandle destinationVaRange = {};
    bool sourceVaMapped = false;
    bool destinationVaMapped = false;

    auto cleanup = [&]()
    {
        commandBuffer.destroy();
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

    if (!commandBuffer.begin())
    {
        return fail("command buffer begin");
    }
    if (!commandBuffer.addReferencedBuffer(&sourceBuffer) ||
        !commandBuffer.addReferencedBuffer(&destinationBuffer))
    {
        return fail("referenced buffer tracking");
    }
    if (!Sdma::writeCopyPacket(device, commandBuffer,
                               sourceGpuAddress, destinationGpuAddress, copySize))
    {
        return fail("copy packet encoding");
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
    printf("SDMA linear buffer copy passed (%llu bytes)\n", (unsigned long long)copySize);
    return true;
}

int main()
{
    printf("Hello World!\n");

    // Run custom utility tests
    Tests::runAllHashMapTests();

    uint32_t count = 0;
    GPU::EnumeratePhysicalDevices(nullptr, &count);
    printf("Number of Devices: %u\n", count);

    GPU::PhysicalDevice *devices = new GPU::PhysicalDevice[count];

    GPU::EnumeratePhysicalDevices(devices, &count);

    int32_t chosen = -1;
    for (uint32_t i = 0; i < count; i++)
    {
        GPU::DeviceProperties properties;
        if (!devices[i].getProperties(&properties))
        {
            printf("[%u] failed to query properties\n", i);
            continue;
        }

        printf("[%u] %s\n", i, properties.name);
        printf("    type:         %s\n", properties.integrated ? "integrated" : "discrete");
        printf("    architecture: %s\n", properties.architecture);
        printf("    vram:         %llu MB\n", (unsigned long long)(properties.videoRamBytes / (1024 * 1024)));
        printf("    max clock:    %u MHz\n", properties.maxClockMegahertz);
        printf("    supported:    %s\n", properties.supported ? "yes" : "no");

        // Prefer a supported discrete GPU, otherwise the first supported one
        if (properties.supported && chosen < 0)
        {
            chosen = (int32_t)i;
        }
        if (properties.supported && !properties.integrated)
        {
            chosen = (int32_t)i;
        }
    }

    if (chosen >= 0)
    {
        printf("Using device %d\n", chosen);

        GPU::Amd::Device device;
        if (!device.init(devices[chosen].getPath()))
        {
            delete[] devices;
            return 1;
        }

        device.info.print();
        printf("\n");

        // Run full memory test suite
        GPU::Amd::Tests::runAllMemoryTests(device);

        // Run full queue test suite
        GPU::Amd::Tests::runAllQueueTests(device);

        // Run command buffer test suite
        GPU::Amd::Tests::runAllCommandBufferTests(device);

        runSdmaQueueTest(device);

        device.destroy();
    }
    else
    {
        printf("No usable GPU found\n");
    }

    for (uint32_t i = 0; i < count; i++)
        devices[i].destroy();

    delete[] devices;
    return 0;
}
