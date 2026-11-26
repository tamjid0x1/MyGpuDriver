#pragma once

#include <cstdint>
#include "Types.hpp"

namespace GPU
{
    typedef void *DeviceHandle;

    struct DeviceProperties
    {
        char name[256] = {};
        char architecture[64] = {};
        Vendor vendor = Vendor::Unknown;
        PciInfo pciInfo = {};
        bool integrated = false;
        bool supported = false;
        uint64_t videoRamBytes = 0;
        uint32_t maxClockMegahertz;
        void *vendorSpecificProperties;
    };

    struct Driver
    {
        const char *name;
        Vendor vendor;
        bool (*createDevice)(const char *path, DeviceHandle *outHandle);
        void (*destroyDevice)(DeviceHandle handle);
        bool (*getProperties)(const char *path, const PciInfo &info, DeviceProperties *outProperties);
    };

    extern const Driver AmdDriver;
    extern const Driver IntelDriver;
    extern const Driver NvidiaDriver;

    const Driver *getDriver(Vendor vendor);
}