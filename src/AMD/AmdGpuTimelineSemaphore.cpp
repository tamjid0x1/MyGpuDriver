#include "AMD/AmdGpuTimelineSemaphore.hpp"

namespace GPU::Amd
{
    bool TimelineSemaphore::init(Device &device, uint64_t initialValue)
    {
        destroy();

        if (!device.info.hasSyncobj)
        {
            return false;
        }

        uint32_t handle = 0;
        if (amdgpu_cs_create_syncobj(device.getDevice(), &handle) < 0)
        {
            return false;
        }

        this->device = &device;
        syncObject = handle;

        if (initialValue != 0 && !signal(initialValue))
        {
            destroy();
            return false;
        }
        return true;
    }

    bool TimelineSemaphore::destroy()
    {
        if (syncObject != 0)
        {
            if (amdgpu_cs_destroy_syncobj(device->getDevice(), syncObject) < 0)
            {
                return false;
            }
        }
        syncObject = 0;
        device = nullptr;
        return true;
    }

    bool TimelineSemaphore::signal(uint64_t value)
    {
        if (!isInitialized())
        {
            return false;
        }

        uint64_t point = value;
        return amdgpu_cs_syncobj_timeline_signal(device->getDevice(), &syncObject, &point, 1) >= 0;
    }

    bool TimelineSemaphore::wait(uint64_t value, uint64_t timeoutNanoseconds)
    {
        if (!isInitialized() || timeoutNanoseconds > INT64_MAX)
        {
            return false;
        }

        uint64_t point = value;
        uint32_t firstSignaled = 0;
        return amdgpu_cs_syncobj_timeline_wait(device->getDevice(), &syncObject, &point, 1,
                                                static_cast<int64_t>(timeoutNanoseconds),
                                                DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT,
                                                &firstSignaled) >= 0;
    }

    bool TimelineSemaphore::getValue(uint64_t &value) const
    {
        if (!isInitialized())
        {
            return false;
        }

        uint32_t handle = syncObject;
        return amdgpu_cs_syncobj_query(device->getDevice(), &handle, &value, 1) >= 0;
    }
}