#include "GPU/Driver.hpp"
#include "AMD/AmdGpuDevice.hpp"
#include <cstdio>
#include <cstring>

namespace GPU
{
    static bool amdGetProperties(const char *path, const PciInfo &pciInfo, DeviceProperties *out)
    {
        (void)pciInfo;
        Amd::Device device;

        if (!device.init(path))
            return false;
        
        strncpy(out->name, device.info.name ? device.info.name : "unknown", sizeof(out->name) - 1);
        out->name[sizeof(out->name) - 1] = '\0';
        out->integrated = device.info.isIntegrated();
        out->supported = true;

        snprintf(out->architecture, sizeof(out->architecture), "GFX%u.%u",
                        device.info.graphicsIpInfo().level.major, device.info.graphicsIpInfo().level.minor);
        out->videoRamBytes = device.info.vramSizeKb * 1024;
        out->maxClockMegahertz = device.info.maxGpuFreqMhz;

        device.destroy();
        return true;
    }

    static bool amdCreateDevice(const char *path, DeviceHandle *outHandle)
    {
        Amd::Device *device = new Amd::Device();
        if (!device->init(path))
        {
            delete device;
            return false;
        }

        *outHandle = device;
        return true;
    }

    static void amdDestroyDevice(DeviceHandle handle)
    {
        Amd::Device *device = (Amd::Device *)handle;
        device->destroy();
        delete device;
    }

    const Driver AmdDriver = {
        "AMD",
        Vendor::Amd,
        amdCreateDevice,
        amdDestroyDevice,
        amdGetProperties};
}