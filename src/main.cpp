#include "trvx/trvx.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    const char *resultToString(TrvxResult result)
    {
        switch (result)
        {
        case TRVX_SUCCESS:
            return "success";
        case TRVX_NOT_READY:
            return "not ready";
        case TRVX_TIMEOUT:
            return "timeout";
        case TRVX_INCOMPLETE:
            return "incomplete";
        case TRVX_ERROR_OUT_OF_HOST_MEMORY:
            return "out of host memory";
        case TRVX_ERROR_OUT_OF_DEVICE_MEMORY:
            return "out of device memory";
        case TRVX_ERROR_INITIALIZATION_FAILED:
            return "initialization failed";
        case TRVX_ERROR_DEVICE_LOST:
            return "device lost";
        case TRVX_ERROR_MEMORY_MAP_FAILED:
            return "memory map failed";
        case TRVX_ERROR_INCOMPATIBLE_DRIVER:
            return "incompatible driver";
        case TRVX_ERROR_INVALID_POINTER:
            return "invalid pointer";
        case TRVX_ERROR_INVALID_QUEUE_FAMILY:
            return "invalid queue family";
        default:
            return "unknown error";
        }
    }

    const char *deviceTypeToString(TrvxPhysicalDeviceType type)
    {
        switch (type)
        {
        case TRVX_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
            return "integrated";
        case TRVX_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
            return "discrete";
        case TRVX_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
            return "virtual";
        case TRVX_PHYSICAL_DEVICE_TYPE_CPU:
            return "cpu";
        default:
            return "other";
        }
    }

    const char *queueTypeToString(TrvxQueueType type)
    {
        switch (type)
        {
        case TRVX_QUEUE_TYPE_UNIVERSAL:
            return "universal";
        case TRVX_QUEUE_TYPE_COMPUTE:
            return "compute";
        case TRVX_QUEUE_TYPE_DMA:
            return "dma";
        default:
            return "unknown";
        }
    }

    const char *queueFlagsToString(TrvxQueueFlags flags, char *buffer, size_t size)
    {
        buffer[0] = '\0';
        auto append = [&](const char *flag)
        {
            if (buffer[0] != '\0')
            {
                strncat(buffer, "|", size - strlen(buffer) - 1);
            }
            strncat(buffer, flag, size - strlen(buffer) - 1);
        };
        if (flags & TRVX_QUEUE_GRAPHICS_BIT)
        {
            append("graphics");
        }
        if (flags & TRVX_QUEUE_COMPUTE_BIT)
        {
            append("compute");
        }
        if (flags & TRVX_QUEUE_TRANSFER_BIT)
        {
            append("transfer");
        }
        return buffer;
    }

    using PFN_trvxCreateDevice =
        TrvxResult (*)(TrvxPhysicalDevice, const TrvxDeviceCreateInfo *, TrvxDevice *);
    using PFN_trvxCmdCopyBuffer =
        TrvxResult (*)(TrvxCommandBuffer, TrvxBuffer, uint64_t, TrvxBuffer, uint64_t, uint64_t);

    bool runCopyFillTest(TrvxDevice device, uint32_t queueFamily, PFN_trvxCmdCopyBuffer cmdCopyBuffer)
    {
        constexpr uint64_t bufferSize = 1 * 1024 * 1024;
        constexpr uint64_t fillSize = 1024;
        constexpr uint32_t fillValue = 0xdeadbeefu;

        TrvxBufferCreateInfo bufferInfo = {};
        bufferInfo.size = bufferSize;
        bufferInfo.usage = TRVX_BUFFER_USAGE_TRANSFER_SRC_BIT | TRVX_BUFFER_USAGE_TRANSFER_DST_BIT;
        bufferInfo.memoryProperties = TRVX_MEMORY_PROPERTY_HOST_VISIBLE_BIT;

        TrvxBuffer source = nullptr;
        TrvxBuffer destination = nullptr;
        TrvxQueue queue = nullptr;
        TrvxCommandBuffer commandBuffer = nullptr;
        TrvxFence fence = nullptr;
        void *sourceCpu = nullptr;
        void *destinationCpu = nullptr;
        bool sourceMapped = false;
        bool destinationMapped = false;

        auto cleanup = [&]()
        {
            if (destinationMapped)
            {
                trvxUnmapBuffer(device, destination);
                destinationMapped = false;
            }
            if (sourceMapped)
            {
                trvxUnmapBuffer(device, source);
                sourceMapped = false;
            }
            if (fence)
            {
                trvxDestroyFence(device, fence);
                fence = nullptr;
            }
            if (commandBuffer)
            {
                trvxDestroyCommandBuffer(device, commandBuffer);
                commandBuffer = nullptr;
            }
            if (destination)
            {
                trvxDestroyBuffer(device, destination);
                destination = nullptr;
            }
            if (source)
            {
                trvxDestroyBuffer(device, source);
                source = nullptr;
            }
        };

        auto fail = [&](const char *step, TrvxResult result)
        {
            printf("  [FAIL] %s: %s\n", step, resultToString(result));
            cleanup();
            return false;
        };

        if (trvxCreateBuffer(device, &bufferInfo, &source) != TRVX_SUCCESS)
        {
            return fail("create source buffer", TRVX_ERROR_OUT_OF_DEVICE_MEMORY);
        }
        if (trvxCreateBuffer(device, &bufferInfo, &destination) != TRVX_SUCCESS)
        {
            return fail("create destination buffer", TRVX_ERROR_OUT_OF_DEVICE_MEMORY);
        }
        if (trvxGetDeviceQueue(device, queueFamily, 0, &queue) != TRVX_SUCCESS)
        {
            return fail("get DMA queue", TRVX_ERROR_UNKNOWN);
        }
        if (trvxCreateCommandBuffer(device, queueFamily, &commandBuffer) != TRVX_SUCCESS)
        {
            return fail("create command buffer", TRVX_ERROR_UNKNOWN);
        }
        if (trvxCreateFence(device, &fence) != TRVX_SUCCESS)
        {
            return fail("create fence", TRVX_ERROR_UNKNOWN);
        }

        TrvxResult mapResult = trvxMapBuffer(device, source, &sourceCpu);
        if (mapResult != TRVX_SUCCESS)
        {
            return fail("map source buffer", mapResult);
        }
        sourceMapped = true;

        mapResult = trvxMapBuffer(device, destination, &destinationCpu);
        if (mapResult != TRVX_SUCCESS)
        {
            return fail("map destination buffer", mapResult);
        }
        destinationMapped = true;

        {
            auto *sourceDwords = static_cast<uint32_t *>(sourceCpu);
            auto *destinationDwords = static_cast<uint32_t *>(destinationCpu);
            const uint32_t wordCount = static_cast<uint32_t>(bufferSize / sizeof(uint32_t));
            for (uint32_t i = 0; i < wordCount; ++i)
            {
                sourceDwords[i] = 0x7a700000u ^ (i * 2654435761u);
                destinationDwords[i] = 0;
            }
            __sync_synchronize();
        }

        if (trvxBeginCommandBuffer(commandBuffer) != TRVX_SUCCESS)
        {
            return fail("begin command buffer", TRVX_ERROR_UNKNOWN);
        }
        if (cmdCopyBuffer(commandBuffer, source, 0, destination, 0, bufferSize) != TRVX_SUCCESS)
        {
            return fail("record copy (proc addr)", TRVX_ERROR_UNKNOWN);
        }
        if (trvxEndCommandBuffer(commandBuffer) != TRVX_SUCCESS)
        {
            return fail("end command buffer", TRVX_ERROR_UNKNOWN);
        }
        if (trvxQueueSubmit(queue, commandBuffer, fence) != TRVX_SUCCESS)
        {
            return fail("submit copy", TRVX_ERROR_UNKNOWN);
        }
        if (trvxWaitForFences(device, 1, &fence, 1, TRVX_TIMEOUT_INFINITE) != TRVX_SUCCESS)
        {
            return fail("wait for copy", TRVX_TIMEOUT);
        }

        {
            auto *sourceDwords = static_cast<uint32_t *>(sourceCpu);
            auto *destinationDwords = static_cast<uint32_t *>(destinationCpu);
            const uint32_t wordCount = static_cast<uint32_t>(bufferSize / sizeof(uint32_t));
            for (uint32_t i = 0; i < wordCount; ++i)
            {
                if (destinationDwords[i] != sourceDwords[i])
                {
                    printf("  [FAIL] copy mismatch at dword %u (got 0x%08x, expected 0x%08x)\n",
                           i, destinationDwords[i], sourceDwords[i]);
                    cleanup();
                    return false;
                }
            }
        }
        printf("  [ OK ] SDMA copy verified (%llu bytes)\n", (unsigned long long)bufferSize);

        if (trvxResetFence(device, fence) != TRVX_SUCCESS ||
            trvxBeginCommandBuffer(commandBuffer) != TRVX_SUCCESS ||
            trvxCmdFillBuffer(commandBuffer, destination, 0, fillSize, fillValue) != TRVX_SUCCESS ||
            trvxEndCommandBuffer(commandBuffer) != TRVX_SUCCESS ||
            trvxQueueSubmit(queue, commandBuffer, fence) != TRVX_SUCCESS)
        {
            return fail("record/submit fill", TRVX_ERROR_UNKNOWN);
        }
        if (trvxWaitForFences(device, 1, &fence, 1, TRVX_TIMEOUT_INFINITE) != TRVX_SUCCESS)
        {
            return fail("wait for fill", TRVX_TIMEOUT);
        }

        {
            auto *destinationDwords = static_cast<uint32_t *>(destinationCpu);
            const uint32_t fillDwords = static_cast<uint32_t>(fillSize / sizeof(uint32_t));
            for (uint32_t i = 0; i < fillDwords; ++i)
            {
                if (destinationDwords[i] != fillValue)
                {
                    printf("  [FAIL] fill mismatch at dword %u (got 0x%08x, expected 0x%08x)\n",
                           i, destinationDwords[i], fillValue);
                    cleanup();
                    return false;
                }
            }
        }
        printf("  [ OK ] SDMA fill verified (%llu bytes)\n", (unsigned long long)fillSize);

        cleanup();
        return true;
    }

    bool runSemaphoreTest(TrvxDevice device, uint32_t queueFamily)
    {
        constexpr uint64_t bufferSize = 4096;
        constexpr uint32_t fillValue = 0xA5A5A5A5u;
        constexpr uint64_t timelineValue = 42;

        TrvxBuffer buffer = nullptr;
        TrvxQueue queue = nullptr;
        TrvxCommandBuffer commandBuffer = nullptr;
        TrvxSemaphore timeline = nullptr;
        TrvxSemaphore binary = nullptr;
        TrvxFence fence = nullptr;
        void *cpu = nullptr;
        bool mapped = false;

        auto cleanup = [&]()
        {
            if (mapped)
            {
                trvxUnmapBuffer(device, buffer);
                mapped = false;
            }
            if (fence)
            {
                trvxDestroyFence(device, fence);
                fence = nullptr;
            }
            if (binary)
            {
                trvxDestroySemaphore(device, binary);
                binary = nullptr;
            }
            if (timeline)
            {
                trvxDestroySemaphore(device, timeline);
                timeline = nullptr;
            }
            if (commandBuffer)
            {
                trvxDestroyCommandBuffer(device, commandBuffer);
                commandBuffer = nullptr;
            }
            if (buffer)
            {
                trvxDestroyBuffer(device, buffer);
                buffer = nullptr;
            }
        };

        auto fail = [&](const char *step, TrvxResult result)
        {
            printf("  [FAIL] %s: %s\n", step, resultToString(result));
            cleanup();
            return false;
        };

        TrvxBufferCreateInfo bufferInfo = {};
        bufferInfo.size = bufferSize;
        bufferInfo.usage = TRVX_BUFFER_USAGE_TRANSFER_DST_BIT;
        bufferInfo.memoryProperties = TRVX_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
        if (trvxCreateBuffer(device, &bufferInfo, &buffer) != TRVX_SUCCESS)
        {
            return fail("create semaphore buffer", TRVX_ERROR_OUT_OF_DEVICE_MEMORY);
        }
        if (trvxGetDeviceQueue(device, queueFamily, 0, &queue) != TRVX_SUCCESS)
        {
            return fail("get DMA queue", TRVX_ERROR_UNKNOWN);
        }
        if (trvxCreateCommandBuffer(device, queueFamily, &commandBuffer) != TRVX_SUCCESS)
        {
            return fail("create command buffer", TRVX_ERROR_UNKNOWN);
        }
        if (trvxCreateFence(device, &fence) != TRVX_SUCCESS)
        {
            return fail("create fence", TRVX_ERROR_UNKNOWN);
        }

        TrvxSemaphoreCreateInfo timelineInfo = {};
        timelineInfo.type = TRVX_SEMAPHORE_TYPE_TIMELINE;
        timelineInfo.initialValue = 0;
        if (trvxCreateSemaphore(device, &timelineInfo, &timeline) != TRVX_SUCCESS)
        {
            return fail("create timeline semaphore", TRVX_ERROR_UNKNOWN);
        }

        if (trvxBeginCommandBuffer(commandBuffer) != TRVX_SUCCESS ||
            trvxCmdFillBuffer(commandBuffer, buffer, 0, bufferSize, fillValue) != TRVX_SUCCESS ||
            trvxEndCommandBuffer(commandBuffer) != TRVX_SUCCESS)
        {
            return fail("record timeline fill", TRVX_ERROR_UNKNOWN);
        }

        TrvxSemaphoreSubmitInfo signalInfo = {};
        signalInfo.semaphore = timeline;
        signalInfo.value = timelineValue;

        TrvxSubmitInfo submitInfo = {};
        submitInfo.commandBuffer = commandBuffer;
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.signalSemaphores = &signalInfo;

        if (trvxQueueSubmit2(queue, &submitInfo, fence) != TRVX_SUCCESS)
        {
            return fail("submit with timeline signal", TRVX_ERROR_UNKNOWN);
        }

        TrvxSemaphoreSubmitInfo waitInfo = {};
        waitInfo.semaphore = timeline;
        waitInfo.value = timelineValue;
        if (trvxWaitSemaphores(device, 1, &waitInfo, TRVX_TIMEOUT_INFINITE) != TRVX_SUCCESS)
        {
            return fail("host wait on timeline semaphore", TRVX_TIMEOUT);
        }

        uint64_t value = 0;
        if (trvxGetSemaphoreValue(device, timeline, &value) != TRVX_SUCCESS || value < timelineValue)
        {
            return fail("query timeline semaphore value", TRVX_ERROR_UNKNOWN);
        }

        TrvxResult mapResult = trvxMapBuffer(device, buffer, &cpu);
        if (mapResult != TRVX_SUCCESS)
        {
            return fail("map semaphore buffer", mapResult);
        }
        mapped = true;
        {
            auto *dwords = static_cast<uint32_t *>(cpu);
            const uint32_t count = static_cast<uint32_t>(bufferSize / sizeof(uint32_t));
            for (uint32_t i = 0; i < count; ++i)
            {
                if (dwords[i] != fillValue)
                {
                    printf("  [FAIL] timeline fill mismatch at dword %u\n", i);
                    cleanup();
                    return false;
                }
            }
        }
        printf("  [ OK ] timeline semaphore sync verified (value %llu)\n",
               (unsigned long long)value);

        TrvxSemaphoreCreateInfo binaryInfo = {};
        binaryInfo.type = TRVX_SEMAPHORE_TYPE_BINARY;
        if (trvxCreateSemaphore(device, &binaryInfo, &binary) != TRVX_SUCCESS)
        {
            return fail("create binary semaphore", TRVX_ERROR_UNKNOWN);
        }

        if (trvxResetFence(device, fence) != TRVX_SUCCESS ||
            trvxBeginCommandBuffer(commandBuffer) != TRVX_SUCCESS ||
            trvxCmdFillBuffer(commandBuffer, buffer, 0, bufferSize, ~fillValue) != TRVX_SUCCESS ||
            trvxEndCommandBuffer(commandBuffer) != TRVX_SUCCESS)
        {
            return fail("record binary fill", TRVX_ERROR_UNKNOWN);
        }

        signalInfo.semaphore = binary;
        signalInfo.value = 0;
        if (trvxQueueSubmit2(queue, &submitInfo, fence) != TRVX_SUCCESS)
        {
            return fail("submit with binary signal", TRVX_ERROR_UNKNOWN);
        }

        waitInfo.semaphore = binary;
        waitInfo.value = 0;
        if (trvxWaitSemaphores(device, 1, &waitInfo, TRVX_TIMEOUT_INFINITE) != TRVX_SUCCESS)
        {
            return fail("host wait on binary semaphore", TRVX_TIMEOUT);
        }

        {
            auto *dwords = static_cast<uint32_t *>(cpu);
            const uint32_t count = static_cast<uint32_t>(bufferSize / sizeof(uint32_t));
            for (uint32_t i = 0; i < count; ++i)
            {
                if (dwords[i] != ~fillValue)
                {
                    printf("  [FAIL] binary fill mismatch at dword %u\n", i);
                    cleanup();
                    return false;
                }
            }
        }
        if (trvxGetSemaphoreValue(device, binary, &value) != TRVX_SUCCESS || value != 1)
        {
            return fail("query binary semaphore value", TRVX_ERROR_UNKNOWN);
        }
        printf("  [ OK ] binary semaphore sync verified (value %llu)\n",
               (unsigned long long)value);

        cleanup();
        return true;
    }
}

int main()
{
    TrvxApplicationInfo applicationInfo = {};
    applicationInfo.applicationName = "trvxinfo";
    applicationInfo.applicationVersion = 1;
    applicationInfo.apiVersion = TRVX_API_VERSION;

    TrvxInstanceCreateInfo createInfo = {};
    createInfo.applicationInfo = &applicationInfo;

    TrvxInstance instance = nullptr;
    TrvxResult result = trvxCreateInstance(&createInfo, &instance);
    if (result != TRVX_SUCCESS)
    {
        printf("trvxCreateInstance failed: %s\n", resultToString(result));
        return 1;
    }

    TrvxPFN_void_function pCreateInstance = trvxGetInstanceProcAddr(nullptr, "trvxCreateInstance");
    TrvxPFN_void_function pGatedEnumerate = trvxGetInstanceProcAddr(nullptr, "trvxEnumeratePhysicalDevices");
    TrvxPFN_void_function pEnumerate = trvxGetInstanceProcAddr(instance, "trvxEnumeratePhysicalDevices");
    printf("ProcAddr: trvxCreateInstance=%s, null-instance enumerate=%s, instance enumerate=%s\n",
           pCreateInstance ? "resolved" : "missing",
           pGatedEnumerate ? "unexpected" : "correctly gated",
           pEnumerate ? "resolved" : "missing");

    uint32_t deviceCount = 0;
    trvxEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    printf("Physical devices: %u\n", deviceCount);

    std::vector<TrvxPhysicalDevice> devices(deviceCount);
    if (deviceCount > 0)
    {
        trvxEnumeratePhysicalDevices(instance, &deviceCount, devices.data());
    }

    int chosen = -1;
    for (uint32_t i = 0; i < deviceCount; ++i)
    {
        TrvxPhysicalDeviceProperties properties = {};
        trvxGetPhysicalDeviceProperties(devices[i], &properties);

        printf("[%u] %s\n", i, properties.deviceName);
        printf("    driver:        %s\n", properties.driverName);
        printf("    vendor:        0x%04x  device: 0x%04x\n", properties.vendorID, properties.deviceID);
        printf("    type:          %s\n", deviceTypeToString(properties.deviceType));
        printf("    vram:          %llu MB\n", (unsigned long long)(properties.videoMemoryBytes / (1024 * 1024)));
        printf("    max clock:     %u MHz\n", properties.maxClockMegahertz);

        if (chosen < 0 || properties.deviceType == TRVX_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        {
            chosen = static_cast<int>(i);
        }
    }

    if (chosen < 0)
    {
        printf("No usable GPU found\n");
        trvxDestroyInstance(instance);
        return 0;
    }

    printf("Using device %d\n", chosen);

    uint32_t queueFamilyCount = 0;
    trvxGetPhysicalDeviceQueueFamilyProperties(devices[chosen], &queueFamilyCount, nullptr);
    std::vector<TrvxQueueFamilyProperties> queueFamilies(queueFamilyCount);
    if (queueFamilyCount > 0)
    {
        trvxGetPhysicalDeviceQueueFamilyProperties(devices[chosen], &queueFamilyCount, queueFamilies.data());
    }

    int dmaFamily = -1;
    printf("Queue families: %u\n", queueFamilyCount);
    for (uint32_t i = 0; i < queueFamilyCount; ++i)
    {
        char flags[128];
        printf("  [%u] type=%s queues=%u flags=%s\n", i,
               queueTypeToString(queueFamilies[i].type), queueFamilies[i].queueCount,
               queueFlagsToString(queueFamilies[i].queueFlags, flags, sizeof(flags)));

        if (queueFamilies[i].type == TRVX_QUEUE_TYPE_DMA)
        {
            dmaFamily = static_cast<int>(i);
        }
    }

    if (dmaFamily < 0)
    {
        printf("No DMA queue family available\n");
        trvxDestroyInstance(instance);
        return 1;
    }

    auto pCreateDevice = reinterpret_cast<PFN_trvxCreateDevice>(
        trvxGetInstanceProcAddr(instance, "trvxCreateDevice"));
    if (!pCreateDevice)
    {
        printf("trvxGetInstanceProcAddr(trvxCreateDevice) returned NULL\n");
        trvxDestroyInstance(instance);
        return 1;
    }

    TrvxDeviceQueueCreateInfo queueCreateInfo = {};
    queueCreateInfo.queueFamilyIndex = static_cast<uint32_t>(dmaFamily);
    queueCreateInfo.queueCount = 1;

    TrvxDeviceCreateInfo deviceCreateInfo = {};
    deviceCreateInfo.queueCreateInfoCount = 1;
    deviceCreateInfo.queueCreateInfos = &queueCreateInfo;

    TrvxDevice device = nullptr;
    result = pCreateDevice(devices[chosen], &deviceCreateInfo, &device);
    if (result != TRVX_SUCCESS)
    {
        printf("trvxCreateDevice failed: %s\n", resultToString(result));
        trvxDestroyInstance(instance);
        return 1;
    }

    for (uint32_t i = 0; i < queueFamilyCount; ++i)
    {
        TrvxQueue familyQueue = nullptr;
        if (trvxGetDeviceQueue(device, i, 0, &familyQueue) == TRVX_SUCCESS)
        {
            printf("  [ OK ] acquired queue family %u (%s)\n", i,
                   queueTypeToString(queueFamilies[i].type));
        }
        else
        {
            printf("  [FAIL] acquire queue family %u (%s)\n", i,
                   queueTypeToString(queueFamilies[i].type));
        }
    }

    auto pCmdCopyBuffer = reinterpret_cast<PFN_trvxCmdCopyBuffer>(
        trvxGetDeviceProcAddr(device, "trvxCmdCopyBuffer"));
    if (!pCmdCopyBuffer)
    {
        printf("trvxGetDeviceProcAddr(trvxCmdCopyBuffer) returned NULL\n");
        trvxDestroyDevice(device);
        trvxDestroyInstance(instance);
        return 1;
    }

    if (!runCopyFillTest(device, static_cast<uint32_t>(dmaFamily), pCmdCopyBuffer))
    {
        printf("GPU test FAILED\n");
        trvxDestroyDevice(device);
        trvxDestroyInstance(instance);
        return 1;
    }

    if (!runSemaphoreTest(device, static_cast<uint32_t>(dmaFamily)))
    {
        printf("Semaphore test FAILED\n");
        trvxDeviceWaitIdle(device);
        trvxDestroyDevice(device);
        trvxDestroyInstance(instance);
        return 1;
    }

    trvxDeviceWaitIdle(device);
    trvxDestroyDevice(device);
    trvxDestroyInstance(instance);
    printf("All tests passed\n");
    return 0;
}
