#include "AMD/AmdGpuQueue.hpp"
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

    bool Queue::init(Device &device, QueueType type, QueuePriority priority, uint32_t ringIndex)
    {
        amdgpu_context_handle contextHandle;
        if (amdgpu_cs_ctx_create2(device.getDevice(), convertPriority(priority), &contextHandle) < 0)
        {
            return false;
        }
        this->device = &device;
        this->contextHandle = contextHandle;
        this->type = type;
        this->ringIndex = ringIndex;
        return true;
    }

    bool Queue::destroy()
    {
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

    bool Queue::submit(uint64_t gpuAddress, uint32_t dwordCount, uint64_t &fenceSequence)
    {
        CommandChunk chunk = {gpuAddress, dwordCount, nullptr};
        return submit(&chunk, 1, fenceSequence);
    }

    bool Queue::submit(const CommandChunk *chunks, uint32_t chunkCount, uint64_t &fenceSequence)
    {
        if (chunks == nullptr || chunkCount == 0)
        {
            return false;
        }

        // IB descriptors and DRM chunk headers, one per CommandChunk
        constexpr uint32_t stackBufferLimit = 16;
        drm_amdgpu_cs_chunk_ib stackIbData[stackBufferLimit];
        drm_amdgpu_cs_chunk    stackChunks[stackBufferLimit + 1]; // +1 for the BO_HANDLES chunk

        drm_amdgpu_cs_chunk_ib *ibDataArray = stackIbData;
        drm_amdgpu_cs_chunk    *chunkArray  = stackChunks;

        if (chunkCount > stackBufferLimit)
        {
            ibDataArray = new drm_amdgpu_cs_chunk_ib[chunkCount];
            chunkArray  = new drm_amdgpu_cs_chunk[chunkCount + 1];
        }

        uint32_t hwIpType = convertQueueType(type);

        uint64_t sizeAlignBytes = 4;
        switch (type)
        {
        case QueueType::Universal:
            sizeAlignBytes = device->info.gfxIpInfo.indirectBufferAlignment.sizeAlignmentDwords * sizeof(uint32_t);
            break;
        case QueueType::Compute:
            sizeAlignBytes = device->info.computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords * sizeof(uint32_t);
            break;
        case QueueType::Dma:
            sizeAlignBytes = device->info.sdmaIpInfo.indirectBufferAlignment.sizeAlignmentDwords * sizeof(uint32_t);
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

        // Build the BO pinning list from each chunk's buffer.
        // Export each unique buffer as a KMS gem handle so the kernel knows
        // to keep those pages mapped in the GPU page tables for this submission.
        drm_amdgpu_bo_list_entry stackBoEntries[stackBufferLimit];
        uint32_t boCount = 0;

        for (uint32_t i = 0; i < chunkCount; i++)
        {
            if (chunks[i].buffer == nullptr)
            {
                continue;
            }

            uint32_t kmsHandle = 0;
            if (!chunks[i].buffer->exportBuffer(SharedHandleType::Kms, kmsHandle))
            {
                if (chunkCount > stackBufferLimit)
                {
                    delete[] ibDataArray;
                    delete[] chunkArray;
                }
                return false;
            }

            // Deduplicate: same buffer appearing in multiple chunks only needs one entry
            bool alreadyAdded = false;
            for (uint32_t j = 0; j < boCount; j++)
            {
                if (stackBoEntries[j].bo_handle == kmsHandle)
                {
                    alreadyAdded = true;
                    break;
                }
            }

            if (!alreadyAdded && boCount < stackBufferLimit)
            {
                stackBoEntries[boCount]             = {};
                stackBoEntries[boCount].bo_handle   = kmsHandle;
                stackBoEntries[boCount].bo_priority = 0;
                boCount++;
            }
        }

        // Add the BO_HANDLES chunk only if we have BOs to pin
        uint32_t totalChunks = chunkCount;
        drm_amdgpu_bo_list_in boListIn = {};

        if (boCount > 0)
        {
            boListIn.operation    = UINT32_MAX;
            boListIn.list_handle  = UINT32_MAX;
            boListIn.bo_number    = boCount;
            boListIn.bo_info_size = sizeof(drm_amdgpu_bo_list_entry);
            boListIn.bo_info_ptr  = reinterpret_cast<uint64_t>(stackBoEntries);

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
            chunkArray,
            &sequenceNumber);

        if (chunkCount > stackBufferLimit)
        {
            delete[] ibDataArray;
            delete[] chunkArray;
        }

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

    bool Queue::waitFences(
        const Fence *fences,
        uint32_t fenceCount,
        bool waitAll,
        uint64_t timeoutNanoseconds,
        uint32_t *firstSignaledIndex)
    {
        if (fences == nullptr || fenceCount == 0)
        {
            return false;
        }

        constexpr uint32_t stackFenceLimit = 16;
        amdgpu_cs_fence stackFences[stackFenceLimit];
        amdgpu_cs_fence *drmFences = stackFences;

        if (fenceCount > stackFenceLimit)
        {
            drmFences = new amdgpu_cs_fence[fenceCount];
        }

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

        int waitResult = amdgpu_cs_wait_fences(
            drmFences,
            fenceCount,
            waitAll,
            timeoutNanoseconds,
            &status,
            &firstSignaled);

        if (fenceCount > stackFenceLimit)
        {
            delete[] drmFences;
        }

        if (waitResult < 0)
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