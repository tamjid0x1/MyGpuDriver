#include <cstdio>
#include <cstdint>
#include "GPU/PhysicalDevice.hpp"
#include "AMD/AmdGpuMemory.hpp"

int main()
{
    printf("Hello World!\n");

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
        if (properties.supported && (chosen < 0 || !properties.integrated))
            chosen = (int32_t)i;
    }
    if (chosen >= 0)
    {
        printf("Using device %d\n", chosen);

        GPU::Amd::Device device;
        if (!device.init(devices[chosen].getPath()))
        {
            return false;
        }

        device.info.print();

        GPU::Amd::Buffer buffer1;
        bool ok = buffer1.allocate(device, 8192, 4096, GPU::Amd::BufferDomain::Gtt,
             (GPU::Amd::BufferAccessFlags)(GPU::Amd::CpuAccessRequired | GPU::Amd::CpuUncachedSpeculativeWriteCombining));

        if (!ok){
            return false;
        }

        GPU::Amd::VirtualMapping mapping1;

        ok = mapping1.bind(device, buffer1, 4096, 0, 4096, 0, (GPU::Amd::BufferMapFlags)(GPU::Amd::MapReadable | GPU::Amd::MapWritable), GPU::Amd::VirtualAddressRange::None);
        if (!ok){
            return false;
        }

        printf("Allocated GPU Buffer! Virtual Address: 0x%llx\n", (unsigned long long)mapping1.getGpuAddress());
        uint32_t* ptr = (uint32_t*)mapping1.map();
        ptr[0] = 0xdeadbeef;
        printf("Ptr[0] = 0x%x\n", ptr[0]);
        ok = mapping1.unmap();
        if (!ok){
            return false;
        }
        ok = mapping1.unbind();
        if (!ok){
            return false;
        }
        ok = buffer1.destroy();
        if (!ok){
            return false;
        }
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