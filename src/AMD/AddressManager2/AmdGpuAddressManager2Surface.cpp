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
    uint32_t AddressManager2::calculateElementPitch(const ADDR2_COMPUTE_SURFACE_INFO_OUTPUT *addressOutput)
    {
        return addressOutput->epitchIsHeight
                   ? (addressOutput->mipChainHeight - 1)
                   : (addressOutput->mipChainPitch - 1);
    }

    // Returns the micro swizzle type for a non-linear swizzle mode.
    AddrResourceType AddressManager2::getAddressResourceType(const Image *image)
    {
        switch (image->getCreateInfo().imageType)
        {
            case ImageType::Texture1d:
                return ADDR_RSRC_TEX_1D;
            case ImageType::Texture3d:
                return ADDR_RSRC_TEX_3D;
            default:
                return ADDR_RSRC_TEX_2D;
        }
    }
    bool AddressManager2::computeAlignedPlaneDimensions(
        Image *image,
        SubresourceInfo *baseSubresource,
        TileInfo *baseTileInfo,
        AddrSwizzleMode swizzleMode,
        ADDR2_COMPUTE_SURFACE_INFO_OUTPUT *output,
        ADDR2_MIP_INFO *mipInfo) const
    {
        const ImageCreateInfo &createInfo = image->getCreateInfo();

        ADDR2_COMPUTE_SURFACE_INFO_INPUT input = {};
        input.size = sizeof(input);
        input.flags = determineSurfaceFlags(*image, baseSubresource->subresourceId.plane, false);
        input.resourceType = getAddressResourceType(image);
        input.format = Formats::getAddressFormat(baseSubresource->format);
        input.bpp = baseSubresource->bitsPerTexel;
        input.width = baseSubresource->extentTexels.width;
        input.height = baseSubresource->extentTexels.height;
        input.numSlices =
            (createInfo.imageType == ImageType::Texture3d ? createInfo.extent.depth : createInfo.arraySize);
        input.numMipLevels = createInfo.mipLevels;
        input.numSamples = createInfo.samples;
        input.numFrags = createInfo.fragments;
        input.swizzleMode = swizzleMode;

        if ((createInfo.rowPitch > 0) && (createInfo.depthPitch > 0))
        {
            // Convert byte pitches into element units; 96-bit formats use three 32-bit elements per texel.
            const uint32_t bytesPerElement = std::max(1u, baseSubresource->bitsPerTexel >> 3);

            input.pitchInElement = static_cast<uint32_t>(createInfo.rowPitch / bytesPerElement);
            input.sliceAlign = createInfo.depthPitch;
        }

        if (settings.workaroundForceLinearHeight16Alignment &&
            Formats::isYuvPlanar(createInfo.format) &&
            isLinearSwizzleMode(swizzleMode) &&
            (createInfo.usageFlags.videoDecoder != 0))
        {
            constexpr uint32_t linearAlignmentForHeight = 16;

            if (baseSubresource->subresourceId.plane == 0)
            {
                input.height =
                    ((input.height + linearAlignmentForHeight - 1) / linearAlignmentForHeight) *
                    linearAlignmentForHeight;
            }
            else
            {
                const uint32_t doubledHeight = (input.height << 1);
                input.height =
                    (((doubledHeight + linearAlignmentForHeight - 1) / linearAlignmentForHeight) *
                     linearAlignmentForHeight) >>
                    1;
            }
        }

        output->size = sizeof(*output);
        output->pMipInfo = mipInfo;

        ADDR_E_RETURNCODE result = Addr2ComputeSurfaceInfo(addressLibraryHandle, &input, output);
        if (result != ADDR_OK)
        {
            fprintf(stderr, "[AddressManager2] Addr2ComputeSurfaceInfo failed: %d\n", result);
            return false;
        }

        baseTileInfo->elementPitch = calculateElementPitch(output);
        baseTileInfo->mip0InMipTail = (output->mipChainInTail != 0);
        baseTileInfo->mipTailMask =
            ((output->bpp / 8) * output->blockWidth * output->blockHeight * output->blockSlices) - 1;

        return true;
    }

    void AddressManager2::buildTileToken(SubresourceInfo *subresourceInfo, AddrSwizzleMode swizzleMode) const
    {
        const uint32_t bytesPerPixel = std::max(1u, subresourceInfo->bitsPerTexel / 8u);
        uint32_t log2BitsPerPixel = 0;
        for (uint32_t value = bytesPerPixel; value > 1; value >>= 1)
        {
            ++log2BitsPerPixel;
        }

        subresourceInfo->tileToken.bits.elementSize = log2BitsPerPixel;
        subresourceInfo->tileToken.bits.swizzleMode = static_cast<uint32_t>(getSwizzleType(swizzleMode));
    }

    bool AddressManager2::initializeSubresourceInfo(
        Image *image,
        SubresourceInfo *subresourceInfo,
        TileInfo *tileInfo,
        const ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT &surfaceSetting,
        const ADDR2_COMPUTE_SURFACE_INFO_OUTPUT &surfaceInfo) const
    {
        const ImageCreateInfo &createInfo = image->getCreateInfo();
        const ADDR2_MIP_INFO &mipInfo = surfaceInfo.pMipInfo[subresourceInfo->subresourceId.mipLevel];

        subresourceInfo->actualExtentElements.width = mipInfo.pitch;
        subresourceInfo->actualExtentElements.height = mipInfo.height;
        subresourceInfo->actualExtentElements.depth = mipInfo.depth;
        subresourceInfo->mipTailCoord.x = mipInfo.mipTailCoordX;
        subresourceInfo->mipTailCoord.y = mipInfo.mipTailCoordY;
        subresourceInfo->mipTailCoord.z = mipInfo.mipTailCoordZ;

        // Derive element extents and actual texel extents from the texel and element pitch/height ratios.
        if (surfaceInfo.pixelPitch >= surfaceInfo.pitch)
        {
            const uint32_t texelsPerElement = (surfaceInfo.pixelPitch / surfaceInfo.pitch);

            subresourceInfo->extentElements.width =
                roundUpQuotient(subresourceInfo->extentTexels.width, texelsPerElement);
            subresourceInfo->actualExtentTexels.width =
                (subresourceInfo->actualExtentElements.width * texelsPerElement);
        }
        else
        {
            const uint32_t elementsPerTexel = (surfaceInfo.pitch / surfaceInfo.pixelPitch);

            subresourceInfo->extentElements.width = (subresourceInfo->extentTexels.width * elementsPerTexel);
            subresourceInfo->actualExtentTexels.width =
                (subresourceInfo->actualExtentElements.width / elementsPerTexel);
        }

        if (surfaceInfo.pixelHeight >= surfaceInfo.height)
        {
            const uint32_t texelsPerElement = (surfaceInfo.pixelHeight / surfaceInfo.height);

            subresourceInfo->extentElements.height =
                roundUpQuotient(subresourceInfo->extentTexels.height, texelsPerElement);
            subresourceInfo->actualExtentTexels.height =
                (subresourceInfo->actualExtentElements.height * texelsPerElement);
        }
        else
        {
            const uint32_t elementsPerTexel = (surfaceInfo.height / surfaceInfo.pixelHeight);

            subresourceInfo->extentElements.height = (subresourceInfo->extentTexels.height * elementsPerTexel);
            subresourceInfo->actualExtentTexels.height =
                (subresourceInfo->actualExtentElements.height / elementsPerTexel);
        }

        subresourceInfo->extentElements.depth = subresourceInfo->extentTexels.depth;
        subresourceInfo->actualExtentTexels.depth = subresourceInfo->actualExtentElements.depth;
        subresourceInfo->actualArraySize = createInfo.arraySize;

        subresourceInfo->baseAlign = surfaceInfo.baseAlign;

        // Subresource size covers the full mip chain; account for extra 3D slices added by padding.
        subresourceInfo->size = surfaceInfo.sliceSize *
                                ((createInfo.imageType == ImageType::Texture3d)
                                     ? getNumberAddressLibrary3DimensionalSlices(image, surfaceSetting, surfaceInfo)
                                     : 1);

        if (isLinearSwizzleMode(surfaceSetting.swizzleMode) || isGraphics10Plus())
        {
            subresourceInfo->rowPitch = (subresourceInfo->actualExtentElements.width * (surfaceInfo.bpp >> 3));
        }
        else
        {
            subresourceInfo->rowPitch = (surfaceInfo.mipChainPitch * (surfaceInfo.bpp >> 3));
        }

        subresourceInfo->depthPitch = surfaceInfo.sliceSize;

        if (isLinearSwizzleMode(surfaceSetting.swizzleMode))
        {
            subresourceInfo->offset = mipInfo.offset;
            subresourceInfo->blockSize = {};
        }
        else
        {
            subresourceInfo->offset = mipInfo.macroBlockOffset + mipInfo.mipTailOffset;

            subresourceInfo->blockSize.width = surfaceInfo.blockWidth;
            subresourceInfo->blockSize.height = surfaceInfo.blockHeight;
            subresourceInfo->blockSize.depth = surfaceInfo.blockSlices;

            // Compute the swizzle-pattern offset for mipmapped arrays and 2D textures.
            if ((createInfo.mipLevels > 1) &&
                ((createInfo.arraySize > 1) || (createInfo.imageType == ImageType::Texture2d)))
            {
                ADDR2_COMPUTE_SUBRESOURCE_OFFSET_FORSWIZZLEPATTERN_INPUT offsetInput = {};
                ADDR2_COMPUTE_SUBRESOURCE_OFFSET_FORSWIZZLEPATTERN_OUTPUT offsetOutput = {};

                offsetInput.size = sizeof(offsetInput);
                offsetInput.resourceType = getAddressResourceType(image);
                offsetInput.pipeBankXor = tileInfo->pipeBankXor;
                offsetInput.swizzleMode = surfaceSetting.swizzleMode;
                offsetInput.slice = subresourceInfo->subresourceId.arraySlice;
                offsetInput.sliceSize = surfaceInfo.sliceSize;
                offsetInput.macroBlockOffset = mipInfo.macroBlockOffset;
                offsetInput.mipTailOffset = mipInfo.mipTailOffset;

                offsetOutput.size = sizeof(offsetOutput);

                if (Addr2ComputeSubResourceOffsetForSwizzlePattern(addressLibraryHandle, &offsetInput, &offsetOutput) ==
                    ADDR_OK)
                {
                    subresourceInfo->swizzleOffset = offsetOutput.offset;
                }
                else
                {
                    return false;
                }
            }
        }

        // Backing store uses a linear layout, so its mip offsets come directly from mipInfo.offset.
        tileInfo->backingStoreOffset = mipInfo.offset;

        subresourceInfo->swizzleMode = surfaceSetting.swizzleMode;

        // Clear the temporary pMipInfo pointer so it does not outlive the caller's array.
        subresourceInfo->addressOutput = surfaceInfo;
        subresourceInfo->addressOutput.pMipInfo = nullptr;

        buildTileToken(subresourceInfo, surfaceSetting.swizzleMode);

        const uint32_t equationIndex = mipInfo.equationIndex;
        if (surfaceSetting.swizzleMode == ADDR_SW_LINEAR)
        {
            subresourceInfo->swizzleEquationIndex = linearSwizzleEquationIndex;
        }
        else if (equationIndex == ADDR_INVALID_EQUATION_INDEX)
        {
            subresourceInfo->swizzleEquationIndex = invalidSwizzleEquationIndex;
        }
        else
        {
            subresourceInfo->swizzleEquationIndex = static_cast<uint8_t>(equationIndex);
        }

        if (subresourceInfo->subresourceId.mipLevel == 0)
        {
            if ((createInfo.rowPitch != 0) && (subresourceInfo->rowPitch != createInfo.rowPitch))
            {
                return false;
            }
            else if ((createInfo.depthPitch != 0) && (subresourceInfo->depthPitch != createInfo.depthPitch))
            {
                return false;
            }
        }

        return true;
    }

    uint32_t AddressManager2::getNumberAddressLibrary3DimensionalSlices(
        const Image *image,
        const ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT &surfaceSetting,
        const ADDR2_COMPUTE_SURFACE_INFO_OUTPUT &surfaceInfoOutput)
    {
        (void)surfaceSetting;
        if (image->getCreateInfo().imageType != ImageType::Texture3d)
        {
            return image->getCreateInfo().arraySize;
        }
        return (surfaceInfoOutput.sliceSize > 0)
                   ? static_cast<uint32_t>(surfaceInfoOutput.surfSize / surfaceInfoOutput.sliceSize)
                   : image->getCreateInfo().extent.depth;
    }
}
