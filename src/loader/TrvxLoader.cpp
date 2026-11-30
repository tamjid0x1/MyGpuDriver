#include "trvx/trvx.h"
#include "trvx/trvx_driver.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include <dirent.h>
#include <dlfcn.h>
#include <unistd.h>

struct LoadedDriver
{
    void *library = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    std::string manifestPath;
    std::string libraryPath;
};

struct TrvxInstance_T
{
    std::vector<LoadedDriver> drivers;
    std::vector<TrvxPhysicalDevice_T *> physicalDevices;
    bool enumerated = false;
    bool driverLoadAttempted = false;
};

struct TrvxPhysicalDevice_T
{
    TrvxInstance_T *instance = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    std::string path;
    TrvxPhysicalDeviceProperties properties = {};
    std::vector<TrvxQueueFamilyProperties> queueFamilies;
};

struct TrvxDevice_T
{
    TrvxPhysicalDevice_T *physicalDevice = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    TrvxDriverDevice driverDevice = nullptr;
    std::vector<TrvxQueueFamilyProperties> queueFamilies;
    std::vector<TrvxQueue_T *> queues;
};

struct TrvxQueue_T
{
    TrvxDevice_T *device = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    TrvxDriverQueue driverQueue = nullptr;
    TrvxQueueType type = TRVX_QUEUE_TYPE_UNIVERSAL;
    uint32_t familyIndex = 0;
    uint32_t queueIndex = 0;
    uint64_t lastFenceValue = 0;
};

struct TrvxBuffer_T
{
    TrvxDevice_T *device = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    TrvxDriverBuffer driverBuffer = nullptr;
    TrvxMemoryRequirements requirements = {};
};

struct TrvxCommandBuffer_T
{
    TrvxDevice_T *device = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    TrvxDriverCommandBuffer driverCommandBuffer = nullptr;
    TrvxQueueType type = TRVX_QUEUE_TYPE_UNIVERSAL;
};

struct TrvxFence_T
{
    TrvxDevice_T *device = nullptr;
    TrvxQueue_T *queue = nullptr;
    uint64_t value = 0;
};

struct TrvxSemaphore_T
{
    TrvxDevice_T *device = nullptr;
    const TrvxDriverVtable *vtable = nullptr;
    TrvxDriverSemaphore driverSemaphore = nullptr;
    TrvxSemaphoreType type = TRVX_SEMAPHORE_TYPE_BINARY;
};

namespace
{
    enum ProcScope : uint32_t
    {
        ProcScopeGlobal = 1u << 0,
        ProcScopeInstance = 1u << 1,
        ProcScopeDevice = 1u << 2,
    };

    struct ProcEntry
    {
        const char *name;
        TrvxPFN_void_function function;
        uint32_t scope;
    };

    bool readFile(const std::string &path, std::string &out)
    {
        FILE *file = fopen(path.c_str(), "rb");
        if (!file)
        {
            return false;
        }

        char buffer[4096];
        out.clear();
        size_t read = 0;
        while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
        {
            out.append(buffer, read);
        }
        fclose(file);
        return true;
    }

    bool findJsonString(const std::string &json, const std::string &key, std::string &out)
    {
        const std::string needle = "\"" + key + "\"";
        size_t position = json.find(needle);
        if (position == std::string::npos)
        {
            return false;
        }

        position = json.find(':', position + needle.size());
        if (position == std::string::npos)
        {
            return false;
        }

        position = json.find('"', position + 1);
        if (position == std::string::npos)
        {
            return false;
        }

        std::string value;
        for (size_t i = position + 1; i < json.size(); ++i)
        {
            const char c = json[i];
            if (c == '\\' && (i + 1) < json.size())
            {
                value.push_back(json[++i]);
            }
            else if (c == '"')
            {
                out = value;
                return true;
            }
            else
            {
                value.push_back(c);
            }
        }
        return false;
    }

    bool isAbsolutePath(const std::string &path)
    {
        return !path.empty() && path[0] == '/';
    }

    std::string dirnameOf(const std::string &path)
    {
        const size_t slash = path.find_last_of('/');
        if (slash == std::string::npos)
        {
            return ".";
        }
        if (slash == 0)
        {
            return "/";
        }
        return path.substr(0, slash);
    }

    bool hasJsonSuffix(const std::string &name)
    {
        return name.size() > 5 && name.compare(name.size() - 5, 5, ".json") == 0;
    }

    bool getExecutableDir(std::string &out)
    {
        char buffer[4096];
        const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
        if (length <= 0)
        {
            return false;
        }
        buffer[length] = '\0';

        std::string path(buffer);
        const size_t slash = path.find_last_of('/');
        if (slash == std::string::npos)
        {
            return false;
        }
        out = path.substr(0, slash);
        return true;
    }

    void splitPathList(const char *list, std::vector<std::string> &out)
    {
        if (!list)
        {
            return;
        }

        const std::string text(list);
        size_t start = 0;
        while (start <= text.size())
        {
            const size_t end = text.find(':', start);
            const std::string item = text.substr(
                start, end == std::string::npos ? std::string::npos : (end - start));
            if (!item.empty())
            {
                out.push_back(item);
            }
            if (end == std::string::npos)
            {
                break;
            }
            start = end + 1;
        }
    }

    void collectManifestDirectories(std::vector<std::string> &directories)
    {
        splitPathList(getenv("TRVX_DRIVER_PATH"), directories);

        std::string executableDir;
        if (getExecutableDir(executableDir) && !getenv("TRVX_DRIVER_PATH"))
        {
            directories.push_back(executableDir + "/drivers");
        }

        directories.push_back("/usr/local/share/trvx/icd.d");
    }

    bool loadManifest(const std::string &manifestPath, LoadedDriver &out)
    {
        std::string json;
        if (!readFile(manifestPath, json))
        {
            return false;
        }

        std::string libraryPath;
        if (!findJsonString(json, "library_path", libraryPath))
        {
            return false;
        }

        if (!isAbsolutePath(libraryPath))
        {
            libraryPath = dirnameOf(manifestPath) + "/" + libraryPath;
        }

        void *library = dlopen(libraryPath.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!library)
        {
            fprintf(stderr, "trvx: failed to load driver '%s': %s\n", libraryPath.c_str(), dlerror());
            return false;
        }

        auto getInterface = reinterpret_cast<TrvxGetDriverInterfaceFunc>(
            dlsym(library, "trvxGetDriverInterface"));
        if (!getInterface)
        {
            fprintf(stderr, "trvx: '%s' has no trvxGetDriverInterface\n", libraryPath.c_str());
            dlclose(library);
            return false;
        }

        const TrvxDriverVtable *vtable = getInterface(TRVX_DRIVER_INTERFACE_VERSION);
        if (!vtable || vtable->structVersion != TRVX_DRIVER_INTERFACE_VERSION)
        {
            fprintf(stderr, "trvx: '%s' speaks an incompatible driver interface\n", libraryPath.c_str());
            dlclose(library);
            return false;
        }

        out.library = library;
        out.vtable = vtable;
        out.manifestPath = manifestPath;
        out.libraryPath = libraryPath;

        fprintf(stderr, "trvx: loaded driver '%s' (vendor 0x%04x) from %s\n",
                vtable->driverName ? vtable->driverName : "<unknown>",
                vtable->vendorID, libraryPath.c_str());
        return true;
    }

    void loadDrivers(TrvxInstance_T *instance)
    {
        if (instance->driverLoadAttempted)
        {
            return;
        }
        instance->driverLoadAttempted = true;

        std::vector<std::string> directories;
        collectManifestDirectories(directories);

        for (const std::string &directory : directories)
        {
            DIR *dir = opendir(directory.c_str());
            if (!dir)
            {
                continue;
            }

            std::vector<std::string> manifests;
            struct dirent *entry = nullptr;
            while ((entry = readdir(dir)) != nullptr)
            {
                const std::string name(entry->d_name);
                if (hasJsonSuffix(name))
                {
                    manifests.push_back(directory + "/" + name);
                }
            }
            closedir(dir);

            std::sort(manifests.begin(), manifests.end());
            for (const std::string &manifest : manifests)
            {
                LoadedDriver loaded;
                if (loadManifest(manifest, loaded))
                {
                    instance->drivers.push_back(loaded);
                }
            }
        }

        if (instance->drivers.empty())
        {
            fprintf(stderr, "trvx: no GPU drivers found (searched TRVX_DRIVER_PATH and default locations)\n");
        }
    }

    void enumeratePhysicalDevices(TrvxInstance_T *instance)
    {
        if (instance->enumerated)
        {
            return;
        }
        instance->enumerated = true;

        std::vector<std::string> renderNodes;
        DIR *dir = opendir("/dev/dri");
        if (dir)
        {
            struct dirent *entry = nullptr;
            while ((entry = readdir(dir)) != nullptr)
            {
                const std::string name(entry->d_name);
                if (name.rfind("renderD", 0) == 0)
                {
                    renderNodes.push_back("/dev/dri/" + name);
                }
            }
            closedir(dir);
        }
        std::sort(renderNodes.begin(), renderNodes.end());

        for (const std::string &node : renderNodes)
        {
            for (const LoadedDriver &driver : instance->drivers)
            {
                TrvxPhysicalDeviceProperties properties = {};
                if (driver.vtable->queryPhysicalDevice(node.c_str(), &properties) != TRVX_SUCCESS)
                {
                    continue;
                }

                auto *physicalDevice = new (std::nothrow) TrvxPhysicalDevice_T();
                if (!physicalDevice)
                {
                    continue;
                }
                physicalDevice->instance = instance;
                physicalDevice->vtable = driver.vtable;
                physicalDevice->path = node;
                physicalDevice->properties = properties;

                if (driver.vtable->getQueueFamilyProperties)
                {
                    uint32_t familyCount = 0;
                    if (driver.vtable->getQueueFamilyProperties(
                            node.c_str(), &familyCount, nullptr) == TRVX_SUCCESS &&
                        familyCount > 0)
                    {
                        physicalDevice->queueFamilies.resize(familyCount);
                        if (driver.vtable->getQueueFamilyProperties(
                                node.c_str(), &familyCount,
                                physicalDevice->queueFamilies.data()) != TRVX_SUCCESS)
                        {
                            familyCount = 0;
                        }
                        physicalDevice->queueFamilies.resize(familyCount);
                    }
                }

                instance->physicalDevices.push_back(physicalDevice);
            }
        }
    }
}

extern "C"
{
    TrvxResult trvxCreateInstance(const TrvxInstanceCreateInfo *createInfo, TrvxInstance *instance)
    {
        (void)createInfo;
        if (!instance)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *newInstance = new (std::nothrow) TrvxInstance_T();
        if (!newInstance)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }

        loadDrivers(newInstance);
        *instance = newInstance;
        return TRVX_SUCCESS;
    }

    void trvxDestroyInstance(TrvxInstance instance)
    {
        if (!instance)
        {
            return;
        }

        for (TrvxPhysicalDevice_T *physicalDevice : instance->physicalDevices)
        {
            delete physicalDevice;
        }
        for (LoadedDriver &driver : instance->drivers)
        {
            if (driver.library)
            {
                dlclose(driver.library);
            }
        }
        delete instance;
    }

    TrvxResult trvxEnumeratePhysicalDevices(TrvxInstance instance, uint32_t *count, TrvxPhysicalDevice *physicalDevices)
    {
        if (!instance || !count)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        enumeratePhysicalDevices(instance);

        const uint32_t available = static_cast<uint32_t>(instance->physicalDevices.size());
        if (!physicalDevices)
        {
            *count = available;
            return TRVX_SUCCESS;
        }

        const uint32_t copyCount = std::min(*count, available);
        for (uint32_t i = 0; i < copyCount; ++i)
        {
            physicalDevices[i] = instance->physicalDevices[i];
        }
        *count = copyCount;
        return TRVX_SUCCESS;
    }

    void trvxGetPhysicalDeviceProperties(TrvxPhysicalDevice physicalDevice, TrvxPhysicalDeviceProperties *properties)
    {
        if (!physicalDevice || !properties)
        {
            return;
        }
        *properties = physicalDevice->properties;
    }

    TrvxResult trvxGetPhysicalDeviceQueueFamilyProperties(TrvxPhysicalDevice physicalDevice, uint32_t *count,
                                                          TrvxQueueFamilyProperties *properties)
    {
        if (!physicalDevice || !count)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        const uint32_t available = static_cast<uint32_t>(physicalDevice->queueFamilies.size());
        if (!properties)
        {
            *count = available;
            return TRVX_SUCCESS;
        }

        const uint32_t copyCount = std::min(*count, available);
        for (uint32_t i = 0; i < copyCount; ++i)
        {
            properties[i] = physicalDevice->queueFamilies[i];
        }
        *count = copyCount;
        return TRVX_SUCCESS;
    }

    TrvxResult trvxCreateDevice(TrvxPhysicalDevice physicalDevice, const TrvxDeviceCreateInfo *createInfo, TrvxDevice *device)
    {
        if (!physicalDevice || !device)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *newDevice = new (std::nothrow) TrvxDevice_T();
        if (!newDevice)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        newDevice->physicalDevice = physicalDevice;
        newDevice->vtable = physicalDevice->vtable;
        newDevice->queueFamilies = physicalDevice->queueFamilies;

        if (createInfo && createInfo->queueCreateInfoCount > 0)
        {
            if (!createInfo->queueCreateInfos)
            {
                delete newDevice;
                return TRVX_ERROR_INVALID_POINTER;
            }
            for (uint32_t i = 0; i < createInfo->queueCreateInfoCount; ++i)
            {
                const TrvxDeviceQueueCreateInfo &queueInfo = createInfo->queueCreateInfos[i];
                if (queueInfo.queueFamilyIndex >= newDevice->queueFamilies.size())
                {
                    delete newDevice;
                    return TRVX_ERROR_INVALID_QUEUE_FAMILY;
                }
                if (queueInfo.queueCount > newDevice->queueFamilies[queueInfo.queueFamilyIndex].queueCount)
                {
                    delete newDevice;
                    return TRVX_ERROR_TOO_MANY_OBJECTS;
                }
            }
        }

        const TrvxResult result = physicalDevice->vtable->createDevice(
            physicalDevice->path.c_str(), &newDevice->driverDevice);
        if (result != TRVX_SUCCESS)
        {
            delete newDevice;
            return result;
        }

        *device = newDevice;
        return TRVX_SUCCESS;
    }

    void trvxDestroyDevice(TrvxDevice device)
    {
        if (!device)
        {
            return;
        }

        if (device->vtable && device->driverDevice)
        {
            device->vtable->destroyDevice(device->driverDevice);
        }
        for (TrvxQueue_T *queue : device->queues)
        {
            delete queue;
        }
        delete device;
    }

    TrvxResult trvxDeviceWaitIdle(TrvxDevice device)
    {
        if (!device)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if (!device->vtable->deviceWaitIdle)
        {
            return TRVX_SUCCESS;
        }
        return device->vtable->deviceWaitIdle(device->driverDevice);
    }

    TrvxResult trvxGetDeviceQueue(TrvxDevice device, uint32_t queueFamilyIndex, uint32_t queueIndex, TrvxQueue *queue)
    {
        if (!device || !queue)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if (queueFamilyIndex >= device->queueFamilies.size())
        {
            return TRVX_ERROR_INVALID_QUEUE_FAMILY;
        }
        if (queueIndex >= device->queueFamilies[queueFamilyIndex].queueCount)
        {
            return TRVX_ERROR_TOO_MANY_OBJECTS;
        }

        for (TrvxQueue_T *existing : device->queues)
        {
            if (existing->familyIndex == queueFamilyIndex && existing->queueIndex == queueIndex)
            {
                *queue = existing;
                return TRVX_SUCCESS;
            }
        }

        auto *newQueue = new (std::nothrow) TrvxQueue_T();
        if (!newQueue)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        newQueue->device = device;
        newQueue->vtable = device->vtable;
        newQueue->type = device->queueFamilies[queueFamilyIndex].type;
        newQueue->familyIndex = queueFamilyIndex;
        newQueue->queueIndex = queueIndex;

        const TrvxResult result = device->vtable->getQueue(
            device->driverDevice, newQueue->type, queueIndex, &newQueue->driverQueue);
        if (result != TRVX_SUCCESS)
        {
            delete newQueue;
            return result;
        }

        device->queues.push_back(newQueue);
        *queue = newQueue;
        return TRVX_SUCCESS;
    }

    TrvxResult trvxCreateBuffer(TrvxDevice device, const TrvxBufferCreateInfo *createInfo, TrvxBuffer *buffer)
    {
        if (!device || !createInfo || !buffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *newBuffer = new (std::nothrow) TrvxBuffer_T();
        if (!newBuffer)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        newBuffer->device = device;
        newBuffer->vtable = device->vtable;

        const TrvxResult result = device->vtable->createBuffer(
            device->driverDevice, createInfo, &newBuffer->driverBuffer, &newBuffer->requirements);
        if (result != TRVX_SUCCESS)
        {
            delete newBuffer;
            return result;
        }

        *buffer = newBuffer;
        return TRVX_SUCCESS;
    }

    void trvxDestroyBuffer(TrvxDevice device, TrvxBuffer buffer)
    {
        if (!device || !buffer)
        {
            return;
        }
        if (device->vtable->destroyBuffer)
        {
            device->vtable->destroyBuffer(device->driverDevice, buffer->driverBuffer);
        }
        delete buffer;
    }

    void trvxGetBufferMemoryRequirements(TrvxDevice device, TrvxBuffer buffer, TrvxMemoryRequirements *requirements)
    {
        (void)device;
        if (!buffer || !requirements)
        {
            return;
        }
        *requirements = buffer->requirements;
    }

    TrvxResult trvxMapBuffer(TrvxDevice device, TrvxBuffer buffer, void **data)
    {
        if (!device || !buffer || !data)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return device->vtable->mapBuffer(device->driverDevice, buffer->driverBuffer, data);
    }

    TrvxResult trvxUnmapBuffer(TrvxDevice device, TrvxBuffer buffer)
    {
        if (!device || !buffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return device->vtable->unmapBuffer(device->driverDevice, buffer->driverBuffer);
    }

    TrvxResult trvxCreateCommandBuffer(TrvxDevice device, uint32_t queueFamilyIndex, TrvxCommandBuffer *commandBuffer)
    {
        if (!device || !commandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if (queueFamilyIndex >= device->queueFamilies.size())
        {
            return TRVX_ERROR_INVALID_QUEUE_FAMILY;
        }

        const TrvxQueueType type = device->queueFamilies[queueFamilyIndex].type;

        auto *newCommandBuffer = new (std::nothrow) TrvxCommandBuffer_T();
        if (!newCommandBuffer)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        newCommandBuffer->device = device;
        newCommandBuffer->vtable = device->vtable;
        newCommandBuffer->type = type;

        const TrvxResult result = device->vtable->createCommandBuffer(
            device->driverDevice, type, &newCommandBuffer->driverCommandBuffer);
        if (result != TRVX_SUCCESS)
        {
            delete newCommandBuffer;
            return result;
        }

        *commandBuffer = newCommandBuffer;
        return TRVX_SUCCESS;
    }

    void trvxDestroyCommandBuffer(TrvxDevice device, TrvxCommandBuffer commandBuffer)
    {
        if (!device || !commandBuffer)
        {
            return;
        }
        if (device->vtable->destroyCommandBuffer)
        {
            device->vtable->destroyCommandBuffer(device->driverDevice, commandBuffer->driverCommandBuffer);
        }
        delete commandBuffer;
    }

    TrvxResult trvxBeginCommandBuffer(TrvxCommandBuffer commandBuffer)
    {
        if (!commandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return commandBuffer->vtable->beginCommandBuffer(commandBuffer->driverCommandBuffer);
    }

    TrvxResult trvxEndCommandBuffer(TrvxCommandBuffer commandBuffer)
    {
        if (!commandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return commandBuffer->vtable->endCommandBuffer(commandBuffer->driverCommandBuffer);
    }

    TrvxResult trvxCmdCopyBuffer(TrvxCommandBuffer commandBuffer, TrvxBuffer src, uint64_t srcOffset,
                                 TrvxBuffer dst, uint64_t dstOffset, uint64_t size)
    {
        if (!commandBuffer || !src || !dst)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return commandBuffer->vtable->cmdCopyBuffer(
            commandBuffer->driverCommandBuffer, src->driverBuffer, srcOffset,
            dst->driverBuffer, dstOffset, size);
    }

    TrvxResult trvxCmdFillBuffer(TrvxCommandBuffer commandBuffer, TrvxBuffer dst, uint64_t offset,
                                 uint64_t size, uint32_t value)
    {
        if (!commandBuffer || !dst)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return commandBuffer->vtable->cmdFillBuffer(
            commandBuffer->driverCommandBuffer, dst->driverBuffer, offset, size, value);
    }

    TrvxResult trvxCreateFence(TrvxDevice device, TrvxFence *fence)
    {
        if (!device || !fence)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        auto *newFence = new (std::nothrow) TrvxFence_T();
        if (!newFence)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        newFence->device = device;
        *fence = newFence;
        return TRVX_SUCCESS;
    }

    void trvxDestroyFence(TrvxDevice device, TrvxFence fence)
    {
        (void)device;
        delete fence;
    }

    TrvxResult trvxQueueSubmit(TrvxQueue queue, TrvxCommandBuffer commandBuffer, TrvxFence fence)
    {
        if (!queue || !commandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        uint64_t fenceValue = 0;
        const TrvxResult result = queue->vtable->queueSubmit(
            queue->driverQueue, commandBuffer->driverCommandBuffer, &fenceValue);
        if (result != TRVX_SUCCESS)
        {
            return result;
        }

        queue->lastFenceValue = fenceValue;
        if (fence)
        {
            fence->device = queue->device;
            fence->queue = queue;
            fence->value = fenceValue;
        }
        return TRVX_SUCCESS;
    }

    TrvxResult trvxWaitForFences(TrvxDevice device, uint32_t fenceCount, const TrvxFence *fences,
                                 uint32_t waitAll, uint64_t timeout)
    {
        (void)device;
        if (fenceCount > 0 && !fences)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if (fenceCount == 0)
        {
            return TRVX_SUCCESS;
        }

        bool anySignaled = false;
        bool allSignaled = true;

        for (uint32_t i = 0; i < fenceCount; ++i)
        {
            const TrvxFence fence = fences[i];

            bool signaled = true;
            if (fence && fence->value != 0 && fence->queue)
            {
                signaled = fence->queue->vtable->waitFence(
                    fence->queue->driverQueue, fence->value, timeout) == TRVX_SUCCESS;
            }

            anySignaled = anySignaled || signaled;
            allSignaled = allSignaled && signaled;
        }

        const bool satisfied = waitAll ? allSignaled : anySignaled;
        return satisfied ? TRVX_SUCCESS : TRVX_TIMEOUT;
    }

    TrvxResult trvxResetFence(TrvxDevice device, TrvxFence fence)
    {
        (void)device;
        if (!fence)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        fence->value = 0;
        fence->queue = nullptr;
        return TRVX_SUCCESS;
    }

    TrvxResult trvxCreateSemaphore(TrvxDevice device, const TrvxSemaphoreCreateInfo *createInfo,
                                   TrvxSemaphore *semaphore)
    {
        if (!device || !semaphore)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        TrvxSemaphoreCreateInfo info = {};
        if (createInfo)
        {
            info = *createInfo;
        }

        auto *newSemaphore = new (std::nothrow) TrvxSemaphore_T();
        if (!newSemaphore)
        {
            return TRVX_ERROR_OUT_OF_HOST_MEMORY;
        }
        newSemaphore->device = device;
        newSemaphore->vtable = device->vtable;
        newSemaphore->type = info.type;

        const TrvxResult result = device->vtable->createSemaphore(
            device->driverDevice, &info, &newSemaphore->driverSemaphore);
        if (result != TRVX_SUCCESS)
        {
            delete newSemaphore;
            return result;
        }

        *semaphore = newSemaphore;
        return TRVX_SUCCESS;
    }

    void trvxDestroySemaphore(TrvxDevice device, TrvxSemaphore semaphore)
    {
        if (!device || !semaphore)
        {
            return;
        }
        if (device->vtable->destroySemaphore)
        {
            device->vtable->destroySemaphore(device->driverDevice, semaphore->driverSemaphore);
        }
        delete semaphore;
    }

    TrvxResult trvxGetSemaphoreValue(TrvxDevice device, TrvxSemaphore semaphore, uint64_t *value)
    {
        if (!device || !semaphore || !value)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return device->vtable->getSemaphoreValue(device->driverDevice, semaphore->driverSemaphore, value);
    }

    TrvxResult trvxWaitSemaphores(TrvxDevice device, uint32_t semaphoreCount,
                                  const TrvxSemaphoreSubmitInfo *semaphores, uint64_t timeout)
    {
        if (!device || (semaphoreCount > 0 && !semaphores))
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        for (uint32_t i = 0; i < semaphoreCount; ++i)
        {
            const TrvxSemaphoreSubmitInfo &info = semaphores[i];
            if (!info.semaphore)
            {
                return TRVX_ERROR_INVALID_POINTER;
            }
            const TrvxResult result = device->vtable->waitSemaphore(
                device->driverDevice, info.semaphore->driverSemaphore, info.value, timeout);
            if (result != TRVX_SUCCESS)
            {
                return result;
            }
        }
        return TRVX_SUCCESS;
    }

    TrvxResult trvxSignalSemaphore(TrvxDevice device, TrvxSemaphore semaphore, uint64_t value)
    {
        if (!device || !semaphore)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        return device->vtable->signalSemaphore(device->driverDevice, semaphore->driverSemaphore, value);
    }

    TrvxResult trvxQueueSubmit2(TrvxQueue queue, const TrvxSubmitInfo *submitInfo, TrvxFence fence)
    {
        if (!queue || !submitInfo || !submitInfo->commandBuffer)
        {
            return TRVX_ERROR_INVALID_POINTER;
        }
        if ((submitInfo->waitSemaphoreCount > 0 && !submitInfo->waitSemaphores) ||
            (submitInfo->signalSemaphoreCount > 0 && !submitInfo->signalSemaphores))
        {
            return TRVX_ERROR_INVALID_POINTER;
        }

        std::vector<TrvxDriverSemaphoreSubmitInfo> waits;
        waits.reserve(submitInfo->waitSemaphoreCount);
        for (uint32_t i = 0; i < submitInfo->waitSemaphoreCount; ++i)
        {
            const TrvxSemaphoreSubmitInfo &info = submitInfo->waitSemaphores[i];
            if (!info.semaphore)
            {
                return TRVX_ERROR_INVALID_POINTER;
            }
            waits.push_back({info.semaphore->driverSemaphore, info.value});
        }

        std::vector<TrvxDriverSemaphoreSubmitInfo> signals;
        signals.reserve(submitInfo->signalSemaphoreCount);
        for (uint32_t i = 0; i < submitInfo->signalSemaphoreCount; ++i)
        {
            const TrvxSemaphoreSubmitInfo &info = submitInfo->signalSemaphores[i];
            if (!info.semaphore)
            {
                return TRVX_ERROR_INVALID_POINTER;
            }
            signals.push_back({info.semaphore->driverSemaphore, info.value});
        }

        uint64_t fenceValue = 0;
        const TrvxResult result = queue->vtable->queueSubmit2(
            queue->driverQueue, submitInfo->commandBuffer->driverCommandBuffer,
            waits.empty() ? nullptr : waits.data(), static_cast<uint32_t>(waits.size()),
            signals.empty() ? nullptr : signals.data(), static_cast<uint32_t>(signals.size()),
            &fenceValue);
        if (result != TRVX_SUCCESS)
        {
            return result;
        }

        queue->lastFenceValue = fenceValue;
        if (fence)
        {
            fence->device = queue->device;
            fence->queue = queue;
            fence->value = fenceValue;
        }
        return TRVX_SUCCESS;
    }

    static const ProcEntry g_procTable[] = {
        {"trvxCreateInstance", reinterpret_cast<TrvxPFN_void_function>(&trvxCreateInstance), ProcScopeGlobal},
        {"trvxGetInstanceProcAddr", reinterpret_cast<TrvxPFN_void_function>(&trvxGetInstanceProcAddr), ProcScopeGlobal},
        {"trvxGetDeviceProcAddr", reinterpret_cast<TrvxPFN_void_function>(&trvxGetDeviceProcAddr), ProcScopeGlobal},

        {"trvxDestroyInstance", reinterpret_cast<TrvxPFN_void_function>(&trvxDestroyInstance), ProcScopeInstance},
        {"trvxEnumeratePhysicalDevices", reinterpret_cast<TrvxPFN_void_function>(&trvxEnumeratePhysicalDevices), ProcScopeInstance},
        {"trvxGetPhysicalDeviceProperties", reinterpret_cast<TrvxPFN_void_function>(&trvxGetPhysicalDeviceProperties), ProcScopeInstance},
        {"trvxGetPhysicalDeviceQueueFamilyProperties", reinterpret_cast<TrvxPFN_void_function>(&trvxGetPhysicalDeviceQueueFamilyProperties), ProcScopeInstance},
        {"trvxCreateDevice", reinterpret_cast<TrvxPFN_void_function>(&trvxCreateDevice), ProcScopeInstance},

        {"trvxDestroyDevice", reinterpret_cast<TrvxPFN_void_function>(&trvxDestroyDevice), ProcScopeDevice},
        {"trvxDeviceWaitIdle", reinterpret_cast<TrvxPFN_void_function>(&trvxDeviceWaitIdle), ProcScopeDevice},
        {"trvxGetDeviceQueue", reinterpret_cast<TrvxPFN_void_function>(&trvxGetDeviceQueue), ProcScopeDevice},
        {"trvxCreateBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxCreateBuffer), ProcScopeDevice},
        {"trvxDestroyBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxDestroyBuffer), ProcScopeDevice},
        {"trvxGetBufferMemoryRequirements", reinterpret_cast<TrvxPFN_void_function>(&trvxGetBufferMemoryRequirements), ProcScopeDevice},
        {"trvxMapBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxMapBuffer), ProcScopeDevice},
        {"trvxUnmapBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxUnmapBuffer), ProcScopeDevice},
        {"trvxCreateCommandBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxCreateCommandBuffer), ProcScopeDevice},
        {"trvxDestroyCommandBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxDestroyCommandBuffer), ProcScopeDevice},
        {"trvxBeginCommandBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxBeginCommandBuffer), ProcScopeDevice},
        {"trvxEndCommandBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxEndCommandBuffer), ProcScopeDevice},
        {"trvxCmdCopyBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxCmdCopyBuffer), ProcScopeDevice},
        {"trvxCmdFillBuffer", reinterpret_cast<TrvxPFN_void_function>(&trvxCmdFillBuffer), ProcScopeDevice},
        {"trvxCreateFence", reinterpret_cast<TrvxPFN_void_function>(&trvxCreateFence), ProcScopeDevice},
        {"trvxDestroyFence", reinterpret_cast<TrvxPFN_void_function>(&trvxDestroyFence), ProcScopeDevice},
        {"trvxQueueSubmit", reinterpret_cast<TrvxPFN_void_function>(&trvxQueueSubmit), ProcScopeDevice},
        {"trvxWaitForFences", reinterpret_cast<TrvxPFN_void_function>(&trvxWaitForFences), ProcScopeDevice},
        {"trvxResetFence", reinterpret_cast<TrvxPFN_void_function>(&trvxResetFence), ProcScopeDevice},
        {"trvxQueueSubmit2", reinterpret_cast<TrvxPFN_void_function>(&trvxQueueSubmit2), ProcScopeDevice},
        {"trvxCreateSemaphore", reinterpret_cast<TrvxPFN_void_function>(&trvxCreateSemaphore), ProcScopeDevice},
        {"trvxDestroySemaphore", reinterpret_cast<TrvxPFN_void_function>(&trvxDestroySemaphore), ProcScopeDevice},
        {"trvxGetSemaphoreValue", reinterpret_cast<TrvxPFN_void_function>(&trvxGetSemaphoreValue), ProcScopeDevice},
        {"trvxWaitSemaphores", reinterpret_cast<TrvxPFN_void_function>(&trvxWaitSemaphores), ProcScopeDevice},
        {"trvxSignalSemaphore", reinterpret_cast<TrvxPFN_void_function>(&trvxSignalSemaphore), ProcScopeDevice},
    };

    static TrvxPFN_void_function lookupProc(const char *name, uint32_t scopeMask)
    {
        if (!name)
        {
            return nullptr;
        }
        for (const ProcEntry &entry : g_procTable)
        {
            if (strcmp(entry.name, name) == 0)
            {
                return (entry.scope & scopeMask) ? entry.function : nullptr;
            }
        }
        return nullptr;
    }

    TrvxPFN_void_function trvxGetInstanceProcAddr(TrvxInstance instance, const char *pName)
    {
        uint32_t scopeMask = ProcScopeGlobal;
        if (instance)
        {
            scopeMask |= ProcScopeInstance | ProcScopeDevice;
        }
        return lookupProc(pName, scopeMask);
    }

    TrvxPFN_void_function trvxGetDeviceProcAddr(TrvxDevice device, const char *pName)
    {
        if (!device)
        {
            return nullptr;
        }
        return lookupProc(pName, ProcScopeDevice);
    }
}
