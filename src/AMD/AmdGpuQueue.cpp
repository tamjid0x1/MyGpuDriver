#include "AMD/AmdGpuQueue.hpp"
#include "AMD/AmdGpuCommandBuffer.hpp"
#include "AMD/AmdGpuTimelineSemaphore.hpp"
#include "SmallBuffer.hpp"
#include "UniqueSet.hpp"
#include <amdgpu.h>
#include <amdgpu_drm.h>

namespace GPU::Amd
{

    static inline uint32_t convertPriority(QueuePriority queuePriority)
    {
        switch (queuePriority)
        {
        case QueuePriority::VeryLow:
        {
            return AMDGPU_CTX_PRIORITY_VERY_LOW;
        }
        case QueuePriority::Low:
        {
            return AMDGPU_CTX_PRIORITY_LOW;
        }
        case QueuePriority::Normal:
        {
            return AMDGPU_CTX_PRIORITY_NORMAL;
        }
        case QueuePriority::High:
        {
            return AMDGPU_CTX_PRIORITY_HIGH;
        }
        case QueuePriority::Realtime:
        {
            return AMDGPU_CTX_PRIORITY_VERY_HIGH;
        }
        default:
        {
            return AMDGPU_CTX_PRIORITY_NORMAL;
        }
        }
    }

    static inline uint32_t convertQueueType(QueueType queueType)
    {
        switch (queueType)
        {
        case QueueType::Universal:
        {
            return AMDGPU_HW_IP_GFX;
        }
        case QueueType::Compute:
        {
            return AMDGPU_HW_IP_COMPUTE;
        }
        case QueueType::Dma:
        {
            return AMDGPU_HW_IP_DMA;
        }
        default:
            return AMDGPU_HW_IP_GFX;
        }
    }

    static const IpInfo *getQueueIpInfo(const Info &info, QueueType queueType)
    {
        switch (queueType)
        {
        case QueueType::Universal:
            return &info.graphicsIpInfo();
        case QueueType::Compute:
            return &info.computeIpInfo();
        case QueueType::Dma:
            return &info.sdmaIpInfo();
        default:
            return nullptr;
        }
    }

    bool Queue::init(Device &device, QueueType type, QueuePriority priority, uint32_t ringIndex)
    {
        const IpInfo *ipInfo = getQueueIpInfo(device.info, type);
        if (!ipInfo || !ipInfo->supported || ringIndex >= 32 ||
            !(ipInfo->availableRingMask & (1u << ringIndex)))
            return false;

        amdgpu_context_handle contextHandle;
        if (amdgpu_cs_ctx_create2(device.getDevice(), convertPriority(priority), &contextHandle) < 0)
        {
            return false;
        }

        if (!residentBufferMap.init(16))
        {
            amdgpu_cs_ctx_free(contextHandle);
            return false;
        }

        if (!cachedResidentKmsHandles.init(16))
        {
            residentBufferMap.destroy();
            amdgpu_cs_ctx_free(contextHandle);
            return false;
        }

        this->device = &device;
        this->contextHandle = contextHandle;
        this->type = type;
        this->ringIndex = ringIndex;
        this->residencyDirty = true;
        return true;
    }

    bool Queue::destroy()
    {
        residentBufferMap.destroy();
        cachedResidentKmsHandles.destroy();
        residencyDirty = true;

        if (contextHandle)
        {
            if (amdgpu_cs_ctx_free((amdgpu_context_handle)(contextHandle)) < 0)
            {
                return false;
            }
            contextHandle = nullptr;
        }
        return true;
    }

    bool Queue::addResidentBuffers(Buffer *const *buffers, uint32_t count)
    {
        if (buffers == nullptr || count == 0)
        {
            return true;
        }

        for (uint32_t i = 0; i < count; i++)
        {
            if (buffers[i] == nullptr)
            {
                continue;
            }

            bool alreadyExists = false;
            uint32_t *refCount = nullptr;
            if (!residentBufferMap.findAllocate(buffers[i], alreadyExists, &refCount))
            {
                return false;
            }

            if (alreadyExists)
            {
                (*refCount)++;
            }
            else
            {
                *refCount = 1;
                residencyDirty = true;
            }
        }
        return true;
    }

    void Queue::removeResidentBuffers(Buffer *const *buffers, uint32_t count, bool forceRemove)
    {
        if (buffers == nullptr || count == 0)
        {
            return;
        }

        for (uint32_t i = 0; i < count; i++)
        {
            if (buffers[i] == nullptr)
            {
                continue;
            }

            uint32_t *refCount = residentBufferMap.find(buffers[i]);
            if (refCount != nullptr)
            {
                if (*refCount > 0)
                {
                    (*refCount)--;
                }
                if (*refCount == 0 || forceRemove)
                {
                    residentBufferMap.erase(buffers[i]);
                    residencyDirty = true;
                }
            }
        }
    }

    bool Queue::addResidentBuffer(Buffer *buffer)
    {
        return addResidentBuffers(&buffer, 1);
    }

    void Queue::removeResidentBuffer(Buffer *buffer, bool forceRemove)
    {
        removeResidentBuffers(&buffer, 1, forceRemove);
    }

    bool Queue::submit(uint64_t gpuAddress, uint32_t dwordCount, Buffer *buffer, uint64_t &fenceSequence)
    {
        CommandChunk chunk = {gpuAddress, dwordCount};
        Buffer *const bufferList[1] = {buffer};
        uint32_t bufferCount = (buffer != nullptr) ? 1 : 0;
        return submit(&chunk, 1, bufferList, bufferCount, fenceSequence);
    }

    bool Queue::submit(const CommandChunk *chunks, uint32_t chunkCount, uint64_t &fenceSequence)
    {
        return submit(chunks, chunkCount, nullptr, 0, fenceSequence);
    }

    bool Queue::submit(const CommandBuffer &cmdBuffer, uint64_t &fenceSequence)
    {
        return submit(cmdBuffer,
                      static_cast<const TimelineSemaphorePoint *>(nullptr), 0,
                      static_cast<const TimelineSemaphorePoint *>(nullptr), 0,
                      fenceSequence);
    }

    bool Queue::submit(const CommandBuffer &cmdBuffer,
                       TimelineSemaphore *waitSemaphore, uint64_t waitValue,
                       TimelineSemaphore *signalSemaphore, uint64_t signalValue,
                       uint64_t &fenceSequence)
    {
        TimelineSemaphorePoint waitPoint = {waitSemaphore, waitValue};
        TimelineSemaphorePoint signalPoint = {signalSemaphore, signalValue};
        return submit(cmdBuffer,
                      waitSemaphore ? &waitPoint : nullptr, waitSemaphore ? 1 : 0,
                      signalSemaphore ? &signalPoint : nullptr, signalSemaphore ? 1 : 0,
                      fenceSequence);
    }

    bool Queue::submit(const CommandBuffer &cmdBuffer,
                       const TimelineSemaphorePoint *waitPoints, uint32_t waitCount,
                       const TimelineSemaphorePoint *signalPoints, uint32_t signalCount,
                       uint64_t &fenceSequence)
    {
        if (cmdBuffer.isRecording() || (waitCount && !waitPoints) || (signalCount && !signalPoints))
        {
            return false;
        }

        CommandChunk chunk = cmdBuffer.getCommandChunk();
        if (chunk.dwordCount == 0)
        {
            return false;
        }

        const auto &refList = cmdBuffer.getReferencedBuffers();
        return submitInternal(&chunk, 1,
                              const_cast<Buffer *const *>(refList.getSize() > 0 ? &refList[0] : nullptr),
                              static_cast<uint32_t>(refList.getSize()),
                              waitPoints, waitCount, signalPoints, signalCount,
                              fenceSequence);
    }

    bool Queue::submit(const CommandChunk *chunks, uint32_t chunkCount,
                       Buffer *const *referencedBuffers, uint32_t bufferCount,
                       uint64_t &fenceSequence)
    {
        return submitInternal(chunks, chunkCount, referencedBuffers, bufferCount,
                              nullptr, 0, nullptr, 0, fenceSequence);
    }

    bool Queue::submitInternal(const CommandChunk *chunks, uint32_t chunkCount,
                               Buffer *const *referencedBuffers, uint32_t bufferCount,
                               const TimelineSemaphorePoint *waitPoints, uint32_t waitCount,
                               const TimelineSemaphorePoint *signalPoints, uint32_t signalCount,
                               uint64_t &fenceSequence)
    {
        if (chunks == nullptr || chunkCount == 0 ||
            (waitCount && waitPoints == nullptr) || (signalCount && signalPoints == nullptr))
        {
            return false;
        }

        for (uint32_t i = 0; i < waitCount; ++i)
        {
            if (waitPoints[i].semaphore == nullptr || !waitPoints[i].semaphore->isInitialized() ||
                waitPoints[i].semaphore->device != device)
                return false;
        }
        for (uint32_t i = 0; i < signalCount; ++i)
        {
            if (signalPoints[i].semaphore == nullptr || !signalPoints[i].semaphore->isInitialized() ||
                signalPoints[i].semaphore->device != device)
                return false;
        }

        // SmallBuffer keeps up to 16 chunks on the stack, allocating only if count > 16.
        // Stack-allocated chunks are automatically freed at scope exit with no manual delete[].
        SmallBuffer<drm_amdgpu_cs_chunk_ib, 16> ibDataArray(chunkCount);
        SmallBuffer<drm_amdgpu_cs_chunk, 19> chunkArray(static_cast<size_t>(chunkCount) + 3);
        SmallBuffer<drm_amdgpu_cs_chunk_syncobj, 8> timelineWaits(waitCount);
        SmallBuffer<drm_amdgpu_cs_chunk_syncobj, 8> timelineSignals(signalCount);

        uint32_t hwIpType = convertQueueType(type);

        uint64_t sizeAlignBytes = 4;
        switch (type)
        {
        case QueueType::Universal:
            sizeAlignBytes = device->info.graphicsIpInfo().indirectBufferAlignment.sizeAlignmentDwords * sizeof(uint32_t);
            break;
        case QueueType::Compute:
            sizeAlignBytes = device->info.computeIpInfo().indirectBufferAlignment.sizeAlignmentDwords * sizeof(uint32_t);
            break;
        case QueueType::Dma:
            sizeAlignBytes = device->info.sdmaIpInfo().indirectBufferAlignment.sizeAlignmentDwords * sizeof(uint32_t);
            break;
        default:
            break;
        }
        if (sizeAlignBytes == 0) sizeAlignBytes = 4;

        for (uint32_t i = 0; i < chunkCount; i++)
        {
            uint64_t rawBytes = static_cast<uint64_t>(chunks[i].dwordCount) * sizeof(uint32_t);
            // Round up to the hardware IB size alignment
            uint64_t alignedBytes = (rawBytes + sizeAlignBytes - 1) & ~(sizeAlignBytes - 1);

            ibDataArray[i] = {};
            ibDataArray[i].va_start    = chunks[i].gpuAddress;
            ibDataArray[i].ib_bytes    = alignedBytes;
            ibDataArray[i].ip_type     = hwIpType;
            ibDataArray[i].ip_instance = 0;
            ibDataArray[i].ring        = ringIndex;
            ibDataArray[i].flags       = 0;

            chunkArray[i] = {};
            chunkArray[i].chunk_id   = AMDGPU_CHUNK_ID_IB;
            chunkArray[i].length_dw  = sizeof(drm_amdgpu_cs_chunk_ib) / sizeof(uint32_t);
            chunkArray[i].chunk_data = reinterpret_cast<uint64_t>(&ibDataArray[i]);
        }

        uint32_t totalChunks = chunkCount;
        if (waitCount)
        {
            for (uint32_t i = 0; i < waitCount; ++i)
            {
                timelineWaits[i] = {};
                timelineWaits[i].handle = waitPoints[i].semaphore->syncObject;
                timelineWaits[i].point = waitPoints[i].value;
            }
            chunkArray[totalChunks++] = {};
            chunkArray[totalChunks - 1].chunk_id = AMDGPU_CHUNK_ID_SYNCOBJ_TIMELINE_WAIT;
            chunkArray[totalChunks - 1].length_dw = static_cast<uint32_t>(
                waitCount * (sizeof(drm_amdgpu_cs_chunk_syncobj) / sizeof(uint32_t)));
            chunkArray[totalChunks - 1].chunk_data = reinterpret_cast<uint64_t>(timelineWaits.data());
        }
        if (signalCount)
        {
            for (uint32_t i = 0; i < signalCount; ++i)
            {
                timelineSignals[i] = {};
                timelineSignals[i].handle = signalPoints[i].semaphore->syncObject;
                timelineSignals[i].point = signalPoints[i].value;
            }
            chunkArray[totalChunks++] = {};
            chunkArray[totalChunks - 1].chunk_id = AMDGPU_CHUNK_ID_SYNCOBJ_TIMELINE_SIGNAL;
            chunkArray[totalChunks - 1].length_dw = static_cast<uint32_t>(
                signalCount * (sizeof(drm_amdgpu_cs_chunk_syncobj) / sizeof(uint32_t)));
            chunkArray[totalChunks - 1].chunk_data = reinterpret_cast<uint64_t>(timelineSignals.data());
        }

        // Rebuild cached KMS handles if residency changed
        if (residencyDirty)
        {
            cachedResidentKmsHandles.destroy();
            cachedResidentKmsHandles.init(residentBufferMap.getSize() > 0 ? residentBufferMap.getSize() : 4);

            for (auto item : residentBufferMap)
            {
                Buffer *buf = item.key;
                if (buf == nullptr)
                {
                    continue;
                }

                uint32_t kmsHandle = 0;
                if (!buf->exportBuffer(SharedHandleType::Kms, kmsHandle))
                {
                    return false;
                }
                cachedResidentKmsHandles.pushBack(kmsHandle);
            }
            residencyDirty = false;
        }

        // Collect KMS handles for submission
        UniqueSet<uint32_t, 16> uniqueKmsHandles;

        // If there are per-submission buffers, we merge them with the queue's resident handles
        if (referencedBuffers != nullptr && bufferCount > 0)
        {
            for (size_t i = 0; i < cachedResidentKmsHandles.getSize(); i++)
            {
                uniqueKmsHandles.insert(cachedResidentKmsHandles[i]);
            }

            for (uint32_t i = 0; i < bufferCount; i++)
            {
                if (referencedBuffers[i] == nullptr)
                {
                    continue;
                }

                uint32_t kmsHandle = 0;
                if (!referencedBuffers[i]->exportBuffer(SharedHandleType::Kms, kmsHandle))
                {
                    return false;
                }

                uniqueKmsHandles.insert(kmsHandle);
            }
        }

        const uint32_t boCount = (referencedBuffers != nullptr && bufferCount > 0)
            ? static_cast<uint32_t>(uniqueKmsHandles.getSize())
            : static_cast<uint32_t>(cachedResidentKmsHandles.getSize());

        SmallBuffer<drm_amdgpu_bo_list_entry, 16> boEntries(boCount);
        drm_amdgpu_bo_list_in boListIn = {};

        if (boCount > 0)
        {
            if (referencedBuffers != nullptr && bufferCount > 0)
            {
                for (size_t i = 0; i < uniqueKmsHandles.getSize(); i++)
                {
                    boEntries[i] = {};
                    boEntries[i].bo_handle   = uniqueKmsHandles[i];
                    boEntries[i].bo_priority = 0;
                }
            }
            else
            {
                for (size_t i = 0; i < cachedResidentKmsHandles.getSize(); i++)
                {
                    boEntries[i] = {};
                    boEntries[i].bo_handle   = cachedResidentKmsHandles[i];
                    boEntries[i].bo_priority = 0;
                }
            }

            boListIn.operation    = UINT32_MAX;
            boListIn.list_handle  = UINT32_MAX;
            boListIn.bo_number    = boCount;
            boListIn.bo_info_size = sizeof(drm_amdgpu_bo_list_entry);
            boListIn.bo_info_ptr  = reinterpret_cast<uint64_t>(boEntries.data());

            chunkArray[totalChunks] = {};
            chunkArray[totalChunks].chunk_id   = AMDGPU_CHUNK_ID_BO_HANDLES;
            chunkArray[totalChunks].length_dw  = sizeof(drm_amdgpu_bo_list_in) / sizeof(uint32_t);
            chunkArray[totalChunks].chunk_data = reinterpret_cast<uint64_t>(&boListIn);
            totalChunks++;
        }

        uint64_t sequenceNumber = 0;
        int submitResult = amdgpu_cs_submit_raw2(
            device->getDevice(),
            static_cast<amdgpu_context_handle>(contextHandle),
            0,
            totalChunks,
            chunkArray.data(),
            &sequenceNumber);

        if (submitResult < 0)
        {
            return false;
        }

        fenceSequence = sequenceNumber;
        lastSubmittedFence = sequenceNumber;
        return true;
    }

    bool Queue::fenceSignaled(uint64_t fenceSequence, bool &signaled)
    {
        amdgpu_cs_fence fence = {};
        fence.context = (amdgpu_context_handle)contextHandle;
        fence.ip_type = convertQueueType(type);
        fence.ip_instance = 0;
        fence.ring = ringIndex;
        fence.fence = fenceSequence;

        uint32_t expired = 0;
        if (amdgpu_cs_query_fence_status(&fence, 0, 0, &expired) < 0)
        {
            return false;
        }
        signaled = expired != 0;
        return true;
    }
    bool Queue::waitFence(uint64_t fenceSequence, uint64_t timeoutNanoseconds)
    {
        amdgpu_cs_fence fence = {};
        fence.context = (amdgpu_context_handle)contextHandle;
        fence.ip_type = convertQueueType(type);
        fence.ip_instance = 0;
        fence.ring = ringIndex;
        fence.fence = fenceSequence;

        uint32_t status = 0;
        uint32_t firstSignaled = 0;

        if (amdgpu_cs_wait_fences(&fence, 1, false, timeoutNanoseconds, &status, &firstSignaled) < 0)
        {
            return false;
        }
        if (status == 0)
        {
            return false;
        }
        return true;
    }
    bool Queue::waitIdle(uint64_t timeoutNanoseconds)
    {
        if (lastSubmittedFence == 0)
        {
            return true;
        }
        if (!waitFence(lastSubmittedFence, timeoutNanoseconds))
        {
            return false;
        }
        return true;
    }

    bool Queue::waitFences(const Fence *fences, uint32_t fenceCount,
        bool waitAll, uint64_t timeoutNanoseconds, uint32_t *firstSignaledIndex)
    {
        if (fences == nullptr || fenceCount == 0)
        {
            return false;
        }

        SmallBuffer<amdgpu_cs_fence, 16> drmFences(fenceCount);

        for (uint32_t i = 0; i < fenceCount; i++)
        {
            drmFences[i] = {};
            drmFences[i].context = static_cast<amdgpu_context_handle>(fences[i].context.handle);
            drmFences[i].ip_type = convertQueueType(fences[i].type);
            drmFences[i].ip_instance = 0;
            drmFences[i].ring = fences[i].ringIndex;
            drmFences[i].fence = fences[i].sequence;
        }

        uint32_t status = 0;
        uint32_t firstSignaled = 0;

        int result = amdgpu_cs_wait_fences(
            drmFences.data(), fenceCount,
            waitAll, timeoutNanoseconds,
            &status, &firstSignaled
        );

        if (result < 0)
        {
            return false;
        }

        if (status == 0)
        {
            return false;
        }

        if (firstSignaledIndex != nullptr)
        {
            *firstSignaledIndex = firstSignaled;
        }

        return true;
    }
}
