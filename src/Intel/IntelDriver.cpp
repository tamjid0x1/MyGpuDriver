#include "GPU/Driver.hpp"
#include <cstdio>

namespace GPU
{
    static bool intelGetProperties(const char *path, const PciInfo &pci, DeviceProperties *out)
    {
        (void)path;
        snprintf(out->name, sizeof(out->name), "Intel GPU (device 0x%04x)", pci.deviceId);
        out->supported = false;
        return true;
    }

    static bool intelCreateDevice(const char *path, DeviceHandle *outHandle)
    {
        (void)outHandle;
        fprintf(stderr, "intel_driver: Intel GPUs are not supported (%s)\n", path);
        return false;
    }

    static void intelDestroyDevice(DeviceHandle handle)
    {
        (void)handle;
    }

    const Driver IntelDriver = {
        "Intel",
        Vendor::Intel,
        intelCreateDevice,
        intelDestroyDevice,
        intelGetProperties};
}