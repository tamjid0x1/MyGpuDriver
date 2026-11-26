#pragma once
#include "Driver.hpp"
#include "Types.hpp"
#include "String.hpp"

namespace GPU
{
    class PhysicalDevice
    {
    public:
        bool init(const char *path);
        void destroy();
        bool queryPci();

        Vendor getVendor() const;

        bool createDevice();
        void destroyDevice();

        bool getProperties(DeviceProperties *outProperties) const;

        void print() const;
        const char* getPath() const {
            return path.c_str();
        }

    private:
        String path;
        PciInfo pciInfo;
        const Driver *driver = nullptr;
        DeviceHandle deviceHandle = nullptr;
    };

    bool EnumeratePhysicalDevices(PhysicalDevice *outDeviceBuffer, uint32_t *count);
}