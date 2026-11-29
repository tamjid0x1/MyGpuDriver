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
    uint32_t AddressManager2::getBlockSize(AddrSwizzleMode swizzleMode) const
    {
        if (is256ByteSwizzle(swizzleMode))
        {
            return 256;
        }
        if ((swizzleMode == ADDR_SW_4KB_Z) ||
            (swizzleMode == ADDR_SW_4KB_S) ||
            (swizzleMode == ADDR_SW_4KB_D) ||
            (swizzleMode == ADDR_SW_4KB_R) ||
            (swizzleMode == ADDR_SW_4KB_Z_X) ||
            (swizzleMode == ADDR_SW_4KB_S_X) ||
            (swizzleMode == ADDR_SW_4KB_D_X) ||
            (swizzleMode == ADDR_SW_4KB_R_X))
        {
            return 4096;
        }
        if ((swizzleMode == ADDR_SW_256KB_Z_X) ||
            (swizzleMode == ADDR_SW_256KB_S_X) ||
            (swizzleMode == ADDR_SW_256KB_D_X) ||
            (swizzleMode == ADDR_SW_256KB_R_X))
        {
            return 262144;
        }
        if (isLinearSwizzleMode(swizzleMode))
        {
            return 0;
        }
        return 65536;
    }

    bool AddressManager2::isThin(AddrSwizzleMode swizzleMode) const
    {
        if (isLinearSwizzleMode(swizzleMode) || isRotatedSwizzle(swizzleMode))
        {
            return true;
        }
        // Graphics 10 and later treat Z swizzle modes as thin; earlier generations use displayable swizzle modes.
        return isGraphics10Plus() ? isZSwizzle(swizzleMode) : isDisplayableSwizzle(swizzleMode);
    }

    uint32_t AddressManager2::getHardwareSwizzleMode(AddrSwizzleMode swizzleMode) const
    {
        if (isGraphics11())
        {
            static constexpr uint32_t graphics11SwizzleMode[] =
            {
                0x00,
                0x01,
                0x02,
                0x03,
                0x04,
                0x05,
                0x06,
                0x07,
                0x08,
                0x09,
                0x0A,
                0x0B,
                0x0C,
                0x0D,
                0x0E,
                0x0F,
                0x10,
                0x11,
                0x12,
                0x13,
                0x14,
                0x15,
                0x16,
                0x17,
                0x18,
                0x19,
                0x1A,
                0x1B,
                0x1C,
                0x1D,
                0x1E,
                0x1F,
                0x00,
            };
            if (static_cast<size_t>(swizzleMode) < (sizeof(graphics11SwizzleMode) / sizeof(graphics11SwizzleMode[0])))
            {
                return graphics11SwizzleMode[swizzleMode];
            }
            return 0;
        }

        static constexpr uint32_t graphics9SwizzleMode[] =
        {
            0x00,
            0x01,
            0x02,
            0x03,
            0x04,
            0x05,
            0x06,
            0x07,
            0x08,
            0x09,
            0x0A,
            0x0B,
            0x0C,
            0x0D,
            0x0E,
            0x0F,
            0x10,
            0x11,
            0x12,
            0x13,
            0x14,
            0x15,
            0x16,
            0x17,
            0x18,
            0x19,
            0x1A,
            0x1B,
            0x1C,
            0x1D,
            0x1E,
            0x1F,
            0x00,
        };

        if (static_cast<size_t>(swizzleMode) < (sizeof(graphics9SwizzleMode) / sizeof(graphics9SwizzleMode[0])))
        {
            return graphics9SwizzleMode[swizzleMode];
        }
        return 0;
    }
bool AddressManager2::initializeSubresourcesForImage(
        Image *image,
        uint64_t *gpuMemorySize,
        uint64_t *gpuMemoryAlignment,
        ImageMemoryLayout *memoryLayout,
        SubresourceInfo *subresourceInfoList,
        TileInfo *subresourceTileInfoList) const
    {
        const ImageCreateInfo &createInfo = image->getCreateInfo();
        const uint32_t numberOfPlanes = image->getNumPlanes();
        const uint32_t subresourcesPerPlane = createInfo.mipLevels * createInfo.arraySize;

        *gpuMemorySize = 0;
        *gpuMemoryAlignment = 1;
        *memoryLayout = {};

        for (uint32_t plane = 0; plane < numberOfPlanes; ++plane)
        {
            SubresourceInfo *const baseSubresource = subresourceInfoList + (plane * subresourcesPerPlane);
            TileInfo *const baseTileInfo = subresourceTileInfoList + (plane * subresourcesPerPlane);

            ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT surfaceSettingOutput = {};
            if (computePlaneSwizzleMode(image, baseSubresource, false, &surfaceSettingOutput) == false)
            {
                return false;
            }

            ADDR2_MIP_INFO mipInfoList[maxImageMipLevels] = {};
            ADDR2_COMPUTE_SURFACE_INFO_OUTPUT surfaceInfoOutput = {};

            if (computeAlignedPlaneDimensions(
                    image,
                    baseSubresource,
                    baseTileInfo,
                    surfaceSettingOutput.swizzleMode,
                    &surfaceInfoOutput,
                    mipInfoList) == false)
            {
                return false;
            }

            if (plane == 0)
            {
                memoryLayout->prtTileWidth = surfaceInfoOutput.blockWidth;
                memoryLayout->prtTileHeight = surfaceInfoOutput.blockHeight;
                memoryLayout->prtTileDepth = surfaceInfoOutput.blockSlices;
            }

            *gpuMemoryAlignment = std::max(*gpuMemoryAlignment, static_cast<uint64_t>(surfaceInfoOutput.baseAlign));

            for (uint32_t mipLevel = 0; mipLevel < createInfo.mipLevels; ++mipLevel)
            {
                for (uint32_t arraySlice = 0; arraySlice < createInfo.arraySize; ++arraySlice)
                {
                    const SubresourceId subresourceId = {plane, mipLevel, arraySlice};
                    const uint32_t subresourceIndex = image->calculateSubresourceId(subresourceId);
                    SubresourceInfo *subresourceInfo = &subresourceInfoList[subresourceIndex];
                    TileInfo *tileInfo = &subresourceTileInfoList[subresourceIndex];

                    *tileInfo = *baseTileInfo;
                    if (initializeSubresourceInfo(
                            image,
                            subresourceInfo,
                            tileInfo,
                            surfaceSettingOutput,
                            surfaceInfoOutput) == false)
                    {
                        return false;
                    }
                }

                // Propagate swizzle equations from index 0 to index 1 and stop once both are populated.
                const SubresourceInfo *subresourceInfo = image->getSubresourceInfo(plane, mipLevel, 0);
                const uint8_t equationIndex = subresourceInfo->swizzleEquationIndex;
                if ((memoryLayout->swizzleEquationIndices[1] != equationIndex) &&
                    (createInfo.flags.preferSwizzleEquations || createInfo.flags.needSwizzleEquations))
                {
                    if (memoryLayout->swizzleEquationIndices[0] == invalidSwizzleEquationIndex)
                    {
                        // Populate both entries when only one swizzle equation is used.
                        memoryLayout->swizzleEquationIndices[0] = equationIndex;
                        memoryLayout->swizzleEquationIndices[1] = equationIndex;
                    }
                    else if (memoryLayout->swizzleEquationIndices[0] == memoryLayout->swizzleEquationIndices[1])
                    {
                        memoryLayout->swizzleEquationIndices[1] = equationIndex;

                        if ((numberOfPlanes > 1) && (plane != 0))
                        {
                            memoryLayout->swizzleEquationTransitionPlane = static_cast<uint8_t>(plane);
                        }
                        else
                        {
                            memoryLayout->swizzleEquationTransitionMip = static_cast<uint8_t>(mipLevel);
                        }
                    }
                }
            }
        }

        if (isGraphics9())
        {
            address2InitializeSubresourceInfoGraphics9(
                image,
                subresourceInfoList,
                subresourceTileInfoList,
                gpuMemorySize);
        }
        else
        {
            address2InitializeSubresourceInfoGraphics10(
                image,
                subresourceInfoList,
                subresourceTileInfoList,
                gpuMemorySize);
        }

        // Linear modes and single-mip or single-slice non-2D surfaces use the memory offset as the swizzle offset.
        for (uint32_t index = 0; index < image->getNumSubresources(); ++index)
        {
            SubresourceInfo *subresourceInfo = &subresourceInfoList[index];

            if (isLinearSwizzleMode(subresourceInfo->swizzleMode) ||
                (createInfo.mipLevels == 1) ||
                ((createInfo.imageType != ImageType::Texture2d) && (createInfo.arraySize == 1)))
            {
                subresourceInfo->swizzleOffset = subresourceInfo->offset;
            }
        }

        memoryLayout->dataSize = *gpuMemorySize;
        memoryLayout->dataAlignment = *gpuMemoryAlignment;

        return true;
    }
}
