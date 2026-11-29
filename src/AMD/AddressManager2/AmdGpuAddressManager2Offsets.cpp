#include "AMD/AddressManager2/AmdGpuAddressManager2.hpp"
#include "AMD/AmdGpuImage.hpp"
#include "AMD/AmdGpuMath.hpp"
#include "core/addrlib.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace GPU::Amd
{
    void AddressManager2::computeTilesInMipTail(
        const Image &image,
        uint32_t plane,
        uint32_t *tilesInMipTail) const
    {
        const ImageCreateInfo &createInfo = image.getCreateInfo();

        if (createInfo.imageType == ImageType::Texture3d)
        {
            const uint32_t mipLevel = (createInfo.mipLevels > 0) ? (createInfo.mipLevels - 1) : 0;
            const SubresourceInfo *subresourceInfo = image.getSubresourceInfo(plane, mipLevel, 0);

            const uint32_t tileDepth =
                (subresourceInfo != nullptr) ? std::max(1u, subresourceInfo->addressOutput.blockSlices) : 1u;
            const uint32_t depth = (subresourceInfo != nullptr) ? subresourceInfo->extentElements.depth : 1u;

            *tilesInMipTail = (depth + tileDepth - 1) / tileDepth;
        }
        else
        {
            *tilesInMipTail = 1;
        }
    }

    uint32_t AddressManager2::getStereoRightEyePipeBankXor(
        const Image &image,
        const SubresourceInfo *subresourceInfo,
        const ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT &surfaceSetting,
        uint32_t basePipeBankXor) const
    {
        ADDR2_COMPUTE_SLICE_PIPEBANKXOR_INPUT sliceXorInput = {};
        ADDR2_COMPUTE_SLICE_PIPEBANKXOR_OUTPUT sliceXorOutput = {};
        const ImageCreateInfo &createInfo = image.getCreateInfo();

        sliceXorInput.size = sizeof(sliceXorInput);
        sliceXorInput.swizzleMode = surfaceSetting.swizzleMode;
        sliceXorInput.resourceType = surfaceSetting.resourceType;
        sliceXorInput.bpe = std::max(1u, subresourceInfo->bitsPerTexel / 8u);
        sliceXorInput.basePipeBankXor = basePipeBankXor;
        sliceXorInput.slice = 1;
        sliceXorInput.numSamples = createInfo.samples;

        if (Addr2ComputeSlicePipeBankXor(addressLibraryHandle, &sliceXorInput, &sliceXorOutput) != ADDR_OK)
        {
            return 0;
        }

        return sliceXorOutput.pipeBankXor;
    }

    void AddressManager2::address2InitializeSubresourceInfoGraphics9(
        Image *image,
        SubresourceInfo *subresourceInfoList,
        TileInfo *subresourceTileInfoList,
        uint64_t *gpuMemorySize) const
    {
        const uint32_t totalSubresources = image->getNumSubresources();

        for (uint32_t index = 0; index < totalSubresources; ++index)
        {
            SubresourceInfo *subresource = &subresourceInfoList[index];
            TileInfo *tileInfo = &subresourceTileInfoList[index];

            const SubresourceId baseId = {subresource->subresourceId.plane, 0, subresource->subresourceId.arraySlice};
            const uint32_t baseIndex = image->calculateSubresourceId(baseId);
            SubresourceInfo *baseSubresource = &subresourceInfoList[baseIndex];
            TileInfo *baseTileInfo = &subresourceTileInfoList[baseIndex];

            if (subresource->subresourceId.mipLevel == 0)
            {
                subresource->offset += *gpuMemorySize;
                tileInfo->backingStoreOffset += *gpuMemorySize;
                *gpuMemorySize += subresource->size;
            }
            else
            {
                if (baseTileInfo->mip0InMipTail)
                {
                    const uint64_t baseOffsetWithoutMipTail = baseSubresource->offset & (~baseTileInfo->mipTailMask);
                    subresource->offset += baseOffsetWithoutMipTail;
                }
                else
                {
                    subresource->offset += baseSubresource->offset;
                }
                tileInfo->backingStoreOffset += baseTileInfo->backingStoreOffset;
            }
        }
    }

    void AddressManager2::address2InitializeSubresourceInfoGraphics10(
        Image *image,
        SubresourceInfo *subresourceInfoList,
        TileInfo *subresourceTileInfoList,
        uint64_t *gpuMemorySize) const
    {
        const uint32_t totalSubresources = image->getNumSubresources();

        // Graphics 10 and later store planes contiguously, so plane offsets start at the running memory size.
        uint64_t planeOffset = 0;
        uint32_t currentPlane = 0;

        for (uint32_t index = 0; index < totalSubresources; ++index)
        {
            SubresourceInfo *subresource = &subresourceInfoList[index];
            TileInfo *tileInfo = &subresourceTileInfoList[index];

            if (subresource->subresourceId.plane != currentPlane)
            {
                currentPlane = subresource->subresourceId.plane;
                planeOffset = *gpuMemorySize;
            }

            const uint64_t sliceSize = subresource->addressOutput.sliceSize;

            subresource->offset = subresource->offset + planeOffset + (subresource->subresourceId.arraySlice * sliceSize);

            if (subresource->subresourceId.mipLevel == 0)
            {
                *gpuMemorySize += subresource->size;
                tileInfo->backingStoreOffset += *gpuMemorySize;
            }
            else
            {
                const SubresourceId baseId = {subresource->subresourceId.plane, 0, subresource->subresourceId.arraySlice};
                const uint32_t baseIndex = image->calculateSubresourceId(baseId);
                const TileInfo *baseTile = &subresourceTileInfoList[baseIndex];

                tileInfo->backingStoreOffset += baseTile->backingStoreOffset;
            }
        }
    }
}
