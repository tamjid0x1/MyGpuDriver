#include <cstdio>
#include <cstdint>
#include "GPU/PhysicalDevice.hpp"
#include "AMD/AmdGpuDevice.hpp"
#include "tests/AMD/AmdGpuMemoryTests.hpp"
#include "tests/AMD/AmdGpuQueueTests.hpp"
#include "tests/AMD/AmdGpuCommandBufferTests.hpp"
#include "tests/AMD/Oss4DmaCommandBufferTests.hpp"
#include "tests/AMD/AmdGpuImageTests.hpp"
#include "tests/HashMapTests.hpp"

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
        if (properties.supported && chosen < 0){
            chosen = (int32_t)i;
        }
        if (properties.supported && !properties.integrated){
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

        // Run OSS4 DMA command buffer test suite
        GPU::Amd::Tests::runAllOss4DmaCommandBufferTests(device);

        // Run Image (Addrlib) test suite
        GPU::Amd::Tests::runAllImageTests(device);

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
