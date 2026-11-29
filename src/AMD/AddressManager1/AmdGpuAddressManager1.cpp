#include "AMD/AddressManager1/AmdGpuAddressManager1.hpp"
#include "AMD/AmdGpuImage.hpp"
#include "AMD/AmdGpuMath.hpp"
#include "core/addrlib.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace GPU::Amd
{
    static inline uint32_t calculateBytesPerElement(const SubresourceInfo *subresourceInfo)
    {
        return std::max(1u, subresourceInfo->bitsPerTexel >> 3);
    }

    bool AddressManager1::initializeSubresourcesForImage(
        Image *image,
        uint64_t *gpuMemorySize,
        uint64_t *gpuMemoryAlignment,
        ImageMemoryLayout *memoryLayout,
        SubresourceInfo *subresourceInfoList,
        ::GPU::Amd::TileInfo *subresourceTileInfoList) const
    {
        *gpuMemorySize = 0;
        *gpuMemoryAlignment = 1;
        *memoryLayout = {};

        const ImageCreateInfo &createInfo = image->getCreateInfo();
        uint8_t *const tileList = reinterpret_cast<uint8_t *>(subresourceTileInfoList);
        const uint32_t stride = getTileInfoStride();

        int32_t stencilTileIndex = TileIndexUnused;
        uint64_t totalGpuMemorySize = 0;
        uint64_t maximumAlignment = 1;
        bool deltaColorCompressionUnsupported = false;

        for (uint32_t index = 0; index < image->getNumSubresources(); ++index)
        {
            SubresourceInfo *const subresourceInfo = &subresourceInfoList[index];
            TileInfo *const tileInfoEntry = reinterpret_cast<TileInfo *>(tileList + (index * stride));
            TilingCapabilities *const tileCapabilities = reinterpret_cast<TilingCapabilities *>(tileInfoEntry + 1);

            // Linear and YUV surfaces do not use macro tiling; otherwise allow every AddressManager1 mode.
            if ((createInfo.tiling == ImageTiling::Linear) || Formats::isYuv(createInfo.format))
            {
                tileCapabilities->value = 0;
            }
            else
            {
                tileCapabilities->value = 0x1FF;
            }

            ADDR_COMPUTE_SURFACE_INFO_INPUT surfaceInfoInput = {};
            ADDR_COMPUTE_SURFACE_INFO_OUTPUT surfaceInfoOutput = {};
            ADDR_TILEINFO addressTileInfo = {};
            ADDR_QBSTEREOINFO stereoInfo = {};

            surfaceInfoOutput.pTileInfo = &addressTileInfo;
            surfaceInfoOutput.pStereoInfo = &stereoInfo;

            surfaceInfoInput.size = sizeof(surfaceInfoInput);
            surfaceInfoInput.format = Formats::getAddressFormat(subresourceInfo->format);
            surfaceInfoInput.bpp = subresourceInfo->bitsPerTexel;
            surfaceInfoInput.mipLevel = subresourceInfo->subresourceId.mipLevel;
            surfaceInfoInput.slice = subresourceInfo->subresourceId.arraySlice;
            surfaceInfoInput.width = subresourceInfo->extentTexels.width;
            surfaceInfoInput.height = subresourceInfo->extentTexels.height;
            surfaceInfoInput.numSlices = (createInfo.imageType == ImageType::Texture3d)
                                             ? subresourceInfo->extentTexels.depth
                                             : createInfo.arraySize;
            surfaceInfoInput.numMipLevels = createInfo.mipLevels;
            surfaceInfoInput.numSamples = createInfo.samples;
            surfaceInfoInput.numFrags = createInfo.fragments;
            surfaceInfoInput.maxBaseAlign = createInfo.maxBaseAlign;
            surfaceInfoInput.flags = initializeSurfaceInfoFlags(*image, index);
            surfaceInfoInput.tileMode = chooseTileMode(*image, index);
            surfaceInfoInput.tileType = ADDR_DISPLAYABLE;
            surfaceInfoInput.tileIndex = TileIndexUnused;

            const bool isSecondPlaneStencil =
                (image->isStencilPlane(subresourceInfo->subresourceId.plane) && (image->getNumPlanes() > 1));

            // Reuse base tile mode, type, and pitch for higher mip levels and the stencil plane.
            if ((subresourceInfo->subresourceId.mipLevel > 0) || isSecondPlaneStencil)
            {
                const TileInfo *const baseTileInfo = getTileInfo(*image, 0);

                surfaceInfoInput.tileMode = static_cast<AddrTileMode>(baseTileInfo->tileMode);
                surfaceInfoInput.tileType = static_cast<AddrTileType>(baseTileInfo->tileType);
                surfaceInfoInput.basePitch = subresourceInfoList[0].actualExtentTexels.width;
            }

            // Match the depth plane tile index so the stencil plane works with the texture engine.
            if (isSecondPlaneStencil && (subresourceInfo->subresourceId.mipLevel == 0) && (stencilTileIndex != TileIndexUnused))
            {
                surfaceInfoInput.tileIndex = stencilTileIndex;
            }

            const uint32_t bytesPerElement = calculateBytesPerElement(subresourceInfo);
            if ((subresourceInfo->subresourceId.mipLevel == 0) && (createInfo.rowPitch > 0) && (createInfo.depthPitch > 0))
            {
                surfaceInfoInput.pitchAlign = createInfo.rowPitch / bytesPerElement;
                surfaceInfoInput.heightAlign = createInfo.depthPitch / createInfo.rowPitch;
            }

            surfaceInfoOutput.size = sizeof(surfaceInfoOutput);

            ADDR_E_RETURNCODE addressResult =
                AddrComputeSurfaceInfo(addressLibraryHandle, &surfaceInfoInput, &surfaceInfoOutput);
            if (addressResult != ADDR_OK)
            {
                fprintf(
                    stderr,
                    "[AddressManager1] AddrComputeSurfaceInfo failed (result=%d, subresource=%u)\n",
                    addressResult,
                    index);
                return false;
            }

            if ((surfaceInfoOutput.tileMode == ADDR_TM_LINEAR_GENERAL) ||
                (surfaceInfoOutput.tileMode == ADDR_TM_LINEAR_ALIGNED))
            {
                subresourceInfo->swizzleEquationIndex = linearSwizzleEquationIndex;
            }
            else if (surfaceInfoOutput.equationIndex == ADDR_INVALID_EQUATION_INDEX)
            {
                subresourceInfo->swizzleEquationIndex = invalidSwizzleEquationIndex;
            }
            else
            {
                subresourceInfo->swizzleEquationIndex = static_cast<uint8_t>(surfaceInfoOutput.equationIndex);
            }

            subresourceInfo->actualExtentTexels.width = surfaceInfoOutput.pixelPitch;
            subresourceInfo->actualExtentTexels.height = surfaceInfoOutput.pixelHeight;
            subresourceInfo->actualExtentTexels.depth =
                (surfaceInfoInput.flags.volume != 0) ? surfaceInfoOutput.depth : 1;
            subresourceInfo->actualExtentElements.width = surfaceInfoOutput.pitch;
            subresourceInfo->actualExtentElements.height = surfaceInfoOutput.height;
            subresourceInfo->actualExtentElements.depth = subresourceInfo->actualExtentTexels.depth;
            subresourceInfo->actualArraySize = (surfaceInfoInput.flags.volume != 0) ? 1 : surfaceInfoOutput.depth;

            subresourceInfo->blockSize.width = surfaceInfoOutput.blockWidth;
            subresourceInfo->blockSize.height = surfaceInfoOutput.blockHeight;
            subresourceInfo->blockSize.depth = surfaceInfoOutput.blockSlices;

            if (surfaceInfoOutput.pixelPitch >= surfaceInfoOutput.pitch)
            {
                const uint32_t texelsPerElement = surfaceInfoOutput.pixelPitch / surfaceInfoOutput.pitch;
                subresourceInfo->extentElements.width =
                    roundUpQuotient(subresourceInfo->extentTexels.width, texelsPerElement);
            }
            else
            {
                const uint32_t elementsPerTexel = surfaceInfoOutput.pitch / surfaceInfoOutput.pixelPitch;
                subresourceInfo->extentElements.width = subresourceInfo->extentTexels.width * elementsPerTexel;
            }

            if (surfaceInfoOutput.pixelHeight >= surfaceInfoOutput.height)
            {
                const uint32_t texelsPerElement = surfaceInfoOutput.pixelHeight / surfaceInfoOutput.height;
                subresourceInfo->extentElements.height =
                    roundUpQuotient(subresourceInfo->extentTexels.height, texelsPerElement);
            }
            else
            {
                const uint32_t elementsPerTexel = surfaceInfoOutput.height / surfaceInfoOutput.pixelHeight;
                subresourceInfo->extentElements.height = subresourceInfo->extentTexels.height * elementsPerTexel;
            }

            subresourceInfo->extentElements.depth = subresourceInfo->extentTexels.depth;

            subresourceInfo->baseAlign = surfaceInfoOutput.baseAlign;
            subresourceInfo->size = surfaceInfoOutput.sliceSize;

            subresourceInfo->rowPitch = subresourceInfo->actualExtentElements.width * bytesPerElement;
            subresourceInfo->depthPitch = subresourceInfo->actualExtentElements.height * subresourceInfo->rowPitch;

            if (surfaceInfoOutput.dccUnsupport != 0)
            {
                deltaColorCompressionUnsupported = true;
            }
            else if ((surfaceInfoInput.flags.matchStencilTileCfg != 0) &&
                     image->isDepthPlane(subresourceInfo->subresourceId.plane))
            {
                stencilTileIndex = surfaceInfoOutput.stencilTileIdx;
            }

            tileInfoEntry->tileIndex = surfaceInfoOutput.tileIndex;
            tileInfoEntry->macroModeIndex = surfaceInfoOutput.macroModeIndex;

            if (surfaceInfoOutput.pTileInfo != nullptr)
            {
                ADDR_CONVERT_TILEINFOTOHW_INPUT hardwareInput = {};
                hardwareInput.size = sizeof(hardwareInput);
                hardwareInput.tileIndex = TileIndexUnused;
                hardwareInput.macroModeIndex = TileIndexUnused;
                hardwareInput.pTileInfo = surfaceInfoOutput.pTileInfo;

                ADDR_TILEINFO hardwareTile = {};
                ADDR_CONVERT_TILEINFOTOHW_OUTPUT hardwareOutput = {};
                hardwareOutput.size = sizeof(hardwareOutput);
                hardwareOutput.pTileInfo = &hardwareTile;

                addressResult = AddrConvertTileInfoToHW(addressLibraryHandle, &hardwareInput, &hardwareOutput);
                if (addressResult != ADDR_OK)
                {
                    fprintf(
                        stderr,
                        "[AddressManager1] AddrConvertTileInfoToHW failed (result=%d, subresource=%u)\n",
                        addressResult,
                        index);
                    return false;
                }

                tileInfoEntry->banks = hardwareTile.banks;
                tileInfoEntry->bankWidth = hardwareTile.bankWidth;
                tileInfoEntry->bankHeight = hardwareTile.bankHeight;
                tileInfoEntry->macroAspectRatio = hardwareTile.macroAspectRatio;
                tileInfoEntry->tileSplitBytes = hardwareTile.tileSplitBytes;
                tileInfoEntry->pipeConfig = hardwareTile.pipeConfig;
            }

            tileInfoEntry->tileMode = static_cast<uint32_t>(surfaceInfoOutput.tileMode);
            tileInfoEntry->tileType = static_cast<uint32_t>(surfaceInfoOutput.tileType);

            buildTileToken(subresourceInfo, tileInfoEntry);

            // Base subresource alignment gives the tile dimensions for partially resident textures.
            if ((createInfo.flags.prt != 0) && (index == 0))
            {
                memoryLayout->prtTileWidth = surfaceInfoOutput.pitchAlign;
                memoryLayout->prtTileHeight = surfaceInfoOutput.heightAlign;
                memoryLayout->prtTileDepth = surfaceInfoOutput.depthAlign;
            }

            subresourceInfo->offset =
                (totalGpuMemorySize + subresourceInfo->baseAlign - 1) & ~(subresourceInfo->baseAlign - 1);
            subresourceInfo->swizzleOffset = subresourceInfo->offset;
            totalGpuMemorySize = subresourceInfo->offset + subresourceInfo->size;
            maximumAlignment = std::max(maximumAlignment, subresourceInfo->baseAlign);

            const uint8_t equationIndexValue = subresourceInfo->swizzleEquationIndex;
            if (memoryLayout->swizzleEquationIndices[1] != equationIndexValue)
            {
                if (memoryLayout->swizzleEquationIndices[0] == invalidSwizzleEquationIndex)
                {
                    memoryLayout->swizzleEquationIndices[0] = equationIndexValue;
                    memoryLayout->swizzleEquationIndices[1] = equationIndexValue;
                }
                else if (memoryLayout->swizzleEquationIndices[0] == memoryLayout->swizzleEquationIndices[1])
                {
                    memoryLayout->swizzleEquationIndices[1] = equationIndexValue;

                    if ((image->getNumPlanes() > 1) && (subresourceInfo->subresourceId.plane != 0))
                    {
                        memoryLayout->swizzleEquationTransitionPlane =
                            static_cast<uint8_t>(subresourceInfo->subresourceId.plane);
                    }
                    else
                    {
                        memoryLayout->swizzleEquationTransitionMip =
                            static_cast<uint8_t>(subresourceInfo->subresourceId.mipLevel);
                    }
                }
            }
        }

        (void)deltaColorCompressionUnsupported;

        *gpuMemorySize = totalGpuMemorySize;
        *gpuMemoryAlignment = maximumAlignment;
        memoryLayout->dataSize = totalGpuMemorySize;
        memoryLayout->dataAlignment = maximumAlignment;

        return true;
    }
}
