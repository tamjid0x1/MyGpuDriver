#pragma once
#include "Driver.hpp"
#include "Types.hpp"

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
        char* getPath(){
            return path;
        }

    private:
        char *path = nullptr;
        PciInfo pciInfo;
        const Driver *driver = nullptr;
        DeviceHandle deviceHandle = nullptr;
    };

    bool EnumeratePhysicalDevices(PhysicalDevice *outDeviceBuffer, uint32_t *count);
}