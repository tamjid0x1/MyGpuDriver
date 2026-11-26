#include "GPU/Driver.hpp"
#include <cstdio>

namespace GPU
{
    static bool nvidiaGetProperties(const char *path, const PciInfo &pci, DeviceProperties *out)
    {
        (void)path;
        snprintf(out->name, sizeof(out->name), "NVIDIA GPU (device 0x%04x)", pci.deviceId);
        out->supported = false;
        return true;
    }

    static bool nvidiaCreateDevice(const char *path, DeviceHandle *outHandle)
    {
        (void)outHandle;
        fprintf(stderr, "nvidia_driver: NVIDIA GPUs are not supported (%s)\n", path);
        return false;
    }

    static void nvidiaDestroyDevice(DeviceHandle handle)
    {
        (void)handle;
    }

    const Driver NvidiaDriver = {
        "NVIDIA",
        Vendor::Nvidia,
        nvidiaCreateDevice,
        nvidiaDestroyDevice,
        nvidiaGetProperties};
}