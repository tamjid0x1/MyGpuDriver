#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <xf86drm.h>
#include <algorithm>
#include "Vector.hpp"
#include "GPU/PhysicalDevice.hpp"

namespace GPU
{
    const char *vendorToString(Vendor v)
    {
        switch (v)
        {
        case Vendor::Amd:
            return "AMD";
        case Vendor::Intel:
            return "Intel";
        case Vendor::Nvidia:
            return "NVIDIA";
        default:
            return "Unknown";
        }
    }

    static bool isDriverValid(const Driver* driver){
        return driver && driver->createDevice && driver->destroyDevice && driver->getProperties;
    }

    const Driver* getDriver(Vendor vendor){
        const Driver* driver = nullptr;
        switch (vendor){
            case Vendor::Amd:{
                driver = &AmdDriver;
                break;
            }
            case Vendor::Intel:{
                driver = &IntelDriver;
                break;
            }
            case Vendor::Nvidia:{
                driver = &NvidiaDriver;
                break;
            }
            default: {
                break;
            }
        }
        return isDriverValid(driver) ? driver : nullptr;
    }

    bool PhysicalDevice::init(const char *path)
    {
        bool ok = true;

        if (this->path)
        {
            destroy();
        }

        this->path = (char *)malloc(strlen(path) + 1);

        if (!this->path)
        {
            ok = false;
            return ok;
        }

        strcpy(this->path, path);

        ok = queryPci();
        if (!ok)
        {
            destroy();
        }

        driver = getDriver(getVendor());
        if (!driver){
            ok = false;
            destroy();
        }
        return ok;
    }

    void PhysicalDevice::destroy()
    {
        destroyDevice();
        free((void *)this->path);
        this->path = nullptr;
        driver = nullptr;
        pciInfo = {};
    }

    bool PhysicalDevice::queryPci()
    {
        bool ok = true;
        if (path == nullptr)
        {
            return false;
        }
        int fileDescriptor = open(path, O_RDONLY);
        if (fileDescriptor < 0)
        {
            ok = false;
            return ok;
        }

        drmDevicePtr physicalDevice = nullptr;
        if (drmGetDevice(fileDescriptor, &physicalDevice) != 0)
        {
            close(fileDescriptor);
            ok = false;
            return ok;
        }
        ok = ok && physicalDevice->bustype == DRM_BUS_PCI;
        ok = ok && physicalDevice->deviceinfo.pci;

        if (ok)
        {
            drmPciDeviceInfoPtr pciInfo = physicalDevice->deviceinfo.pci;
            this->pciInfo.vendorId = pciInfo->vendor_id;
            this->pciInfo.deviceId = pciInfo->device_id;
            this->pciInfo.subVendorId = pciInfo->subvendor_id;
            this->pciInfo.subDeviceId = pciInfo->subdevice_id;
            this->pciInfo.revisionId = pciInfo->revision_id;
        }

        drmFreeDevice(&physicalDevice);
        close(fileDescriptor);

        return ok;
    }

    Vendor PhysicalDevice::getVendor() const
    {
        switch (pciInfo.vendorId)
        {
        case AmdVendorId:
        {
            return Vendor::Amd;
        }
        case IntelVendorId:
        {
            return Vendor::Intel;
        }
        case NvidiaVendorId:
        {
            return Vendor::Nvidia;
        }
        default:
        {
            return Vendor::Unknown;
        }
        }
    }

    bool PhysicalDevice::createDevice(){
        if (!path || !driver){
            return false;
        }

        if (deviceHandle){
            return true;
        }
        return driver->createDevice(path, &deviceHandle);
    }

    void PhysicalDevice::destroyDevice(){
        if (driver && deviceHandle){
            driver->destroyDevice(deviceHandle);
        }
        deviceHandle = nullptr;
    }

    bool PhysicalDevice::getProperties(DeviceProperties* outProperties) const{
        if (!path || !outProperties){
            return false;
        }

        *outProperties = {};
        outProperties->vendor = getVendor();
        outProperties->pciInfo = pciInfo;
        
        if (!driver){
            snprintf(outProperties->name, sizeof(outProperties->name), "Unkwown GPU (Vendor 0x%04x)", pciInfo.vendorId);
            return true;
        }

        return driver->getProperties(path, pciInfo, outProperties);
    }

    void PhysicalDevice::print() const
    {
        Vendor vendor = getVendor();

        printf("Path: %s\n", path);
        printf("Vendor: %s (0x%04x)\n", vendorToString(vendor), pciInfo.vendorId);
        printf("Device: 0x%04x\n", pciInfo.deviceId);
        printf("Sub Vendor: 0x%04x\n", pciInfo.subVendorId);
        printf("Sub Device: 0x%04x\n", pciInfo.subDeviceId);
        printf("Revision: 0x%02x\n", pciInfo.revisionId);

        DeviceProperties properties;
        if (!getProperties(&properties)){
            return;
        }

        printf("Name: %s\n", properties.name);
        printf("Type: %s\n", properties.integrated ? "integrated" : "discrete");
        printf("Architecture: %s\n", properties.architecture);
        printf("Video RAM: %llu MB\n", (unsigned long long)(properties.videoRamBytes / (1024 * 1024)));
        printf("Max Clock: %u Megahertz\n", properties.maxClockMegahertz);
        printf("Supported: %s\n", properties.supported ? "yes" : "no");
    }

    bool EnumeratePhysicalDevices(PhysicalDevice *outDeviceBuffer, uint32_t *count)
    {
        bool ok = true;
        if (count == nullptr)
        {
            ok = false;
            return ok;
        }

        DIR *directRenderingManagerDirectory = opendir("/dev/dri");

        Vector<char *> renderPaths;
        if (!renderPaths.init())
        {
            ok = false;
            return ok;
        }

        if (directRenderingManagerDirectory)
        {
            dirent *directRenderingManagerDirectoryEntry;
            do
            {
                directRenderingManagerDirectoryEntry = readdir(directRenderingManagerDirectory);
                if (!directRenderingManagerDirectoryEntry)
                {
                    break;
                }
                printf("Direct Rendering Manager Directory Entry: %s\n", directRenderingManagerDirectoryEntry->d_name);
                const char *directRenderingManagerDirectoryEntryName = directRenderingManagerDirectoryEntry->d_name;
                if (strncmp(directRenderingManagerDirectoryEntryName, "renderD", sizeof("renderD") - 1) != 0)
                {
                    continue;
                }

                char buffer[256 + sizeof("/dev/dri/")];

                int length = snprintf(buffer, sizeof(buffer), "/dev/dri/%s", directRenderingManagerDirectoryEntryName);

                if (length < 0 || (size_t)length >= sizeof(buffer))
                {
                    continue;
                }

                char *path = (char *)malloc(strlen(buffer) + 1);

                if (!path)
                {
                    continue;
                }

                strcpy(path, buffer);

                if (!renderPaths.pushBack(path))
                {
                    free(path);
                }
            } while (directRenderingManagerDirectoryEntry);
            closedir(directRenderingManagerDirectory);
        }

        for (size_t i = 0; i < renderPaths.getSize(); i++)
        {
            printf("Render node entry path: %s\n", renderPaths[i]);
        }

        if (!outDeviceBuffer)
        {
            *count = renderPaths.getSize();
            for (size_t i = 0; i < renderPaths.getSize(); i++)
            {
                free(renderPaths[i]);
            }
            renderPaths.destroy();
            ok = true;
            return ok;
        }

        uint32_t fillCount = std::min(*count, (uint32_t)renderPaths.getSize());

        uint32_t written = 0;

        for (uint32_t i = 0; i < fillCount; i++)
        {
            if (outDeviceBuffer[written].init(renderPaths[i]))
            {
                written++;
            }
        }

        *count = written;

        for (size_t i = 0; i < renderPaths.getSize(); i++)
        {
            free(renderPaths[i]);
        }
        renderPaths.destroy();
        return ok;
    }
}