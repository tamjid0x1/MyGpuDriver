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
    bool AddressManager2::isLinearSwizzleMode(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_LINEAR) || (swizzleMode == ADDR_SW_LINEAR_GENERAL);
    }

    bool AddressManager2::isStandardSwizzle(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_256B_S) ||
               (swizzleMode == ADDR_SW_4KB_S) ||
               (swizzleMode == ADDR_SW_64KB_S) ||
               (swizzleMode == ADDR_SW_64KB_S_T) ||
               (swizzleMode == ADDR_SW_4KB_S_X) ||
               (swizzleMode == ADDR_SW_64KB_S_X) ||
               (swizzleMode == ADDR_SW_256KB_S_X);
    }

    bool AddressManager2::is256ByteSwizzle(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_256B_S) ||
               (swizzleMode == ADDR_SW_256B_D) ||
               (swizzleMode == ADDR_SW_256B_R);
    }

    bool AddressManager2::isZSwizzle(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_4KB_Z) ||
               (swizzleMode == ADDR_SW_64KB_Z) ||
               (swizzleMode == ADDR_SW_64KB_Z_T) ||
               (swizzleMode == ADDR_SW_4KB_Z_X) ||
               (swizzleMode == ADDR_SW_64KB_Z_X) ||
               (swizzleMode == ADDR_SW_256KB_Z_X) ||
               (swizzleMode == ADDR_SW_VAR_Z_X);
    }

    bool AddressManager2::isDisplayableSwizzle(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_256B_D) ||
               (swizzleMode == ADDR_SW_4KB_D) ||
               (swizzleMode == ADDR_SW_4KB_D_X) ||
               (swizzleMode == ADDR_SW_64KB_D) ||
               (swizzleMode == ADDR_SW_64KB_D_T) ||
               (swizzleMode == ADDR_SW_64KB_D_X) ||
               (swizzleMode == ADDR_SW_256KB_D_X);
    }

    bool AddressManager2::isRotatedSwizzle(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_256B_R) ||
               (swizzleMode == ADDR_SW_4KB_R) ||
               (swizzleMode == ADDR_SW_4KB_R_X) ||
               (swizzleMode == ADDR_SW_64KB_R) ||
               (swizzleMode == ADDR_SW_64KB_R_T) ||
               (swizzleMode == ADDR_SW_64KB_R_X) ||
               (swizzleMode == ADDR_SW_256KB_R_X) ||
               (swizzleMode == ADDR_SW_VAR_R_X);
    }

    bool AddressManager2::isXorSwizzle(AddrSwizzleMode swizzleMode)
    {
        return (swizzleMode == ADDR_SW_4KB_Z_X) ||
               (swizzleMode == ADDR_SW_4KB_S_X) ||
               (swizzleMode == ADDR_SW_4KB_D_X) ||
               (swizzleMode == ADDR_SW_4KB_R_X) ||
               (swizzleMode == ADDR_SW_64KB_Z_X) ||
               (swizzleMode == ADDR_SW_64KB_S_X) ||
               (swizzleMode == ADDR_SW_64KB_D_X) ||
               (swizzleMode == ADDR_SW_64KB_R_X) ||
               (swizzleMode == ADDR_SW_256KB_Z_X) ||
               (swizzleMode == ADDR_SW_256KB_S_X) ||
               (swizzleMode == ADDR_SW_256KB_D_X) ||
               (swizzleMode == ADDR_SW_256KB_R_X) ||
               (swizzleMode == ADDR_SW_VAR_Z_X) ||
               (swizzleMode == ADDR_SW_VAR_R_X);
    }

    AddrSwType AddressManager2::getSwizzleType(AddrSwizzleMode swizzleMode)
    {
        if (isZSwizzle(swizzleMode))
        {
            return ADDR_SW_Z;
        }
        if (isStandardSwizzle(swizzleMode))
        {
            return ADDR_SW_S;
        }
        if (isDisplayableSwizzle(swizzleMode))
        {
            return ADDR_SW_D;
        }
        if (isRotatedSwizzle(swizzleMode))
        {
            return ADDR_SW_R;
        }
        // Linear swizzle type encoding used by the address library.
        return static_cast<AddrSwType>(4);
    }
    AddrSwType AddressManager2::getMicroSwizzle(AddrSwizzleMode swizzleMode)
    {
        if (isLinearSwizzleMode(swizzleMode))
        {
            return static_cast<AddrSwType>(4);
        }
        return getSwizzleType(swizzleMode);
    }

    bool AddressManager2::isNonBlockCompressedViewCompatible(AddrSwizzleMode swizzleMode, ImageType imageType)
    {
        if (imageType == ImageType::Texture2d)
        {
            return true;
        }

        if (imageType == ImageType::Texture3d)
        {
            return (swizzleMode == ADDR_SW_64KB_Z_X) ||
                   (swizzleMode == ADDR_SW_64KB_R_X)
#if ADDR_GFX11_BUILD
                   || (swizzleMode == ADDR_SW_256KB_Z_X) ||
                   (swizzleMode == ADDR_SW_256KB_R_X)
#endif
                ;
        }

        return false;
    }

    bool AddressManager2::isValidToOverride(AddrSwizzleMode primarySwizzleMode, ADDR2_SWMODE_SET validSwizzleModeSet)
    {
        return (validSwizzleModeSet.value & (1u << static_cast<uint32_t>(primarySwizzleMode))) != 0;
    }
ADDR_E_RETURNCODE AddressManager2::graphics11ChooseSwizzleMode(
        const SubresourceInfo *baseSubresource,
        const ADDR2_GET_PREFERRED_SURF_SETTING_INPUT *input,
        ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const
    {
        ADDR2_SWMODE_SET allowedSwizzleModeSet = output->validSwModeSet;

        Addr2GetAllowedBlockSet(addressLibraryHandle, allowedSwizzleModeSet, output->resourceType, &(output->validBlockSet));
        Addr2GetAllowedSwSet(addressLibraryHandle, allowedSwizzleModeSet, &(output->validSwTypeSet));

        const AddrResourceType resourceType = input->resourceType;
        const ADDR2_BLOCK_SET forbiddenBlock = input->forbiddenBlock;

        allowedSwizzleModeSet.value &=
            forbiddenBlock.linear ? ~Graphics11LinearSwizzleModeMask : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.micro ? ~Graphics11Block256ByteSwizzleModeMask : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.macroThin4KB
                ? ((resourceType == ADDR_RSRC_TEX_3D) ? ~0u : ~Graphics11Block4KilobyteSwizzleModeMask)
                : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.macroThick4KB
                ? ((resourceType == ADDR_RSRC_TEX_3D) ? ~Graphics11Resource3DimensionThick4KilobyteSwizzleModeMask : ~0u)
                : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.macroThin64KB
                ? ((resourceType == ADDR_RSRC_TEX_3D)
                       ? ~Graphics11Resource3DimensionThin64KilobyteSwizzleModeMask
                       : ~Graphics11Block64KilobyteSwizzleModeMask)
                : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.macroThick64KB
                ? ((resourceType == ADDR_RSRC_TEX_3D) ? ~Graphics11Resource3DimensionThick64KilobyteSwizzleModeMask : ~0u)
                : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.gfx11.thin256KB
                ? ((resourceType == ADDR_RSRC_TEX_3D)
                       ? ~Graphics11Resource3DimensionThin256KilobyteSwizzleModeMask
                       : ~Graphics11Block256KilobyteSwizzleModeMask)
                : ~0u;
        allowedSwizzleModeSet.value &=
            forbiddenBlock.gfx11.thick256KB
                ? ((resourceType == ADDR_RSRC_TEX_3D) ? ~Graphics11Resource3DimensionThick256KilobyteSwizzleModeMask : ~0u)
                : ~0u;

        const ADDR2_SWTYPE_SET preferredSwizzleSet = input->preferredSwSet;
        if (preferredSwizzleSet.value != 0)
        {
            allowedSwizzleModeSet.value &= preferredSwizzleSet.sw_Z ? ~0u : ~Graphics11ZSwizzleModeMask;
            allowedSwizzleModeSet.value &= preferredSwizzleSet.sw_S ? ~0u : ~Graphics11StandardSwizzleModeMask;
            allowedSwizzleModeSet.value &= preferredSwizzleSet.sw_D ? ~0u : ~Graphics11DisplaySwizzleModeMask;
            allowedSwizzleModeSet.value &= preferredSwizzleSet.sw_R ? ~0u : ~Graphics11RenderSwizzleModeMask;
        }

        if (input->noXor)
        {
            allowedSwizzleModeSet.value &= ~Graphics11XorSwizzleModeMask;
        }

        if (input->maxAlign > 0)
        {
            constexpr uint32_t size256Bytes = 256u;
            constexpr uint32_t size4Kilobytes = 4096u;
            constexpr uint32_t size64Kilobytes = 65536u;
            constexpr uint32_t size256Kilobytes = 262144u;

            if (input->maxAlign < size256Kilobytes)
            {
                allowedSwizzleModeSet.value &= ~Graphics11Block256KilobyteSwizzleModeMask;
            }
            if (input->maxAlign < size64Kilobytes)
            {
                allowedSwizzleModeSet.value &= ~Graphics11Block64KilobyteSwizzleModeMask;
            }
            if (input->maxAlign < size4Kilobytes)
            {
                allowedSwizzleModeSet.value &= ~Graphics11Block4KilobyteSwizzleModeMask;
            }
            if (input->maxAlign < size256Bytes)
            {
                allowedSwizzleModeSet.value &= ~Graphics11Block256ByteSwizzleModeMask;
            }
        }

        ADDR_E_RETURNCODE addressResult = ADDR_OK;

        if (allowedSwizzleModeSet.value == Graphics11LinearSwizzleModeMask)
        {
            output->swizzleMode = ADDR_SW_LINEAR;
        }
        else
        {
            const bool computeMinimumSize = ((input->flags.minimizeAlign == 1) || (input->memoryBudget >= 1.0));

            if ((input->height > 1) && (computeMinimumSize == false))
            {
                // Ignore linear swizzle mode for 2D or 3D resources with height greater than 1.
                allowedSwizzleModeSet.swLinear = 0;
            }

            ADDR2_BLOCK_SET allowedBlockSet = {};
            Addr2GetAllowedBlockSet(addressLibraryHandle, allowedSwizzleModeSet, output->resourceType, &allowedBlockSet);

            // Pick a block type when more than one candidate remains.
            if (isPowerOfTwo(allowedBlockSet.value) == false)
            {
                ADDR2_COMPUTE_SURFACE_INFO_INPUT localInput = {};
                localInput.flags = input->flags;
                localInput.resourceType = input->resourceType;
                localInput.format = input->format;
                localInput.width = baseSubresource->extentElements.width;
                localInput.height = baseSubresource->extentElements.height;
                localInput.bpp = localInput.width / baseSubresource->extentTexels.width;
                localInput.numSlices = (input->numSlices > 0) ? input->numSlices : 1;
                localInput.numMipLevels = (input->numMipLevels > 0) ? input->numMipLevels : 1;
                localInput.numSamples = (input->numSamples > 0) ? input->numSamples : 1;
                localInput.numFrags = (input->numFrags > 0) ? input->numFrags : 1;

                AddrSwizzleMode swizzleModes[AddrBlockMaxTiledType] = {};
                swizzleModes[AddrBlockLinear] = ADDR_SW_LINEAR;

                if (output->resourceType == ADDR_RSRC_TEX_3D)
                {
                    swizzleModes[AddrBlockThick4KB] = ADDR_SW_4KB_S_X;
                    swizzleModes[AddrBlockThin64KB] = ADDR_SW_64KB_R_X;
                    swizzleModes[AddrBlockThick64KB] = ADDR_SW_64KB_S_X;
                    swizzleModes[AddrBlockThin256KB] = ADDR_SW_256KB_R_X;
                    swizzleModes[AddrBlockThick256KB] = ADDR_SW_256KB_S_X;
                }
                else
                {
                    swizzleModes[AddrBlockMicro] = ADDR_SW_256B_D;
                    swizzleModes[AddrBlockThin4KB] = ADDR_SW_4KB_D_X;
                    swizzleModes[AddrBlockThin64KB] = ADDR_SW_64KB_D_X;
                    swizzleModes[AddrBlockThin256KB] = ADDR_SW_256KB_D_X;
                }

                uint64_t paddedSizes[AddrBlockMaxTiledType] = {};

                const uint32_t ratioLow = computeMinimumSize ? 1 : (input->flags.opt4space ? 3 : 2);
                const uint32_t ratioHigh = computeMinimumSize ? 1 : (input->flags.opt4space ? 2 : 1);
                uint32_t minimumSizeBlock = AddrBlockMicro;
                uint64_t minimumSize = 0;

                ADDR2_COMPUTE_SURFACE_INFO_OUTPUT localOutput = {};
                localOutput.size = sizeof(localOutput);

                for (uint32_t index = AddrBlockLinear; index < AddrBlockMaxTiledType; ++index)
                {
                    if (Addr2IsBlockTypeAvailable(allowedBlockSet, static_cast<AddrBlockType>(index)))
                    {
                        localInput.swizzleMode = swizzleModes[index];

                        addressResult = Addr2ComputeSurfaceInfo(addressLibraryHandle, &localInput, &localOutput);
                        if (addressResult == ADDR_OK)
                        {
                            paddedSizes[index] = localOutput.surfSize;

                            if ((minimumSize == 0) ||
                                Addr2BlockTypeWithinMemoryBudget(minimumSize, paddedSizes[index], ratioLow, ratioHigh))
                            {
                                minimumSize = paddedSizes[index];
                                minimumSizeBlock = index;
                            }
                        }
                        else
                        {
                            break;
                        }
                    }
                }

                if (input->memoryBudget > 1.0)
                {
                    // Skip smaller block candidates when a larger block achieved the minimum size.
                    switch (minimumSizeBlock)
                    {
                        case AddrBlockThick256KB:
                            allowedBlockSet.gfx11.thin256KB = 0;
                            break;
                        case AddrBlockThin256KB:
                            allowedBlockSet.macroThick64KB = 0;
                            break;
                        case AddrBlockThick64KB:
                            allowedBlockSet.macroThin64KB = 0;
                            break;
                        case AddrBlockThin64KB:
                            allowedBlockSet.macroThick4KB = 0;
                            break;
                        case AddrBlockThick4KB:
                            allowedBlockSet.macroThin4KB = 0;
                            break;
                        case AddrBlockThin4KB:
                            allowedBlockSet.micro = 0;
                            break;
                        case AddrBlockMicro:
                            allowedBlockSet.linear = 0;
                            break;
                        default:
                            break;
                    }

                    for (uint32_t index = AddrBlockMicro; index < AddrBlockMaxTiledType; ++index)
                    {
                        if ((index != minimumSizeBlock) &&
                            Addr2IsBlockTypeAvailable(allowedBlockSet, static_cast<AddrBlockType>(index)))
                        {
                            if (Addr2BlockTypeWithinMemoryBudget(
                                    minimumSize,
                                    paddedSizes[index],
                                    0,
                                    0,
                                    input->memoryBudget) == false)
                            {
                                allowedBlockSet.value &= ~(1u << (index - 1));
                            }
                        }
                    }

                    if (isPowerOfTwo(allowedBlockSet.value) == false)
                    {
                        allowedBlockSet.linear = 0;
                    }

                    minimumSizeBlock = calculateLog2(allowedBlockSet.value) + 1;
                    if (minimumSizeBlock == static_cast<uint32_t>(AddrBlockMaxTiledType))
                    {
                        minimumSizeBlock = AddrBlockLinear;
                    }
                }

                switch (minimumSizeBlock)
                {
                    case AddrBlockLinear:
                        allowedSwizzleModeSet.value &= Graphics11LinearSwizzleModeMask;
                        break;
                    case AddrBlockMicro:
                        allowedSwizzleModeSet.value &= Graphics11Block256ByteSwizzleModeMask;
                        break;
                    case AddrBlockThin4KB:
                        allowedSwizzleModeSet.value &= Graphics11Block4KilobyteSwizzleModeMask;
                        break;
                    case AddrBlockThick4KB:
                        allowedSwizzleModeSet.value &= Graphics11Resource3DimensionThick4KilobyteSwizzleModeMask;
                        break;
                    case AddrBlockThin64KB:
                        allowedSwizzleModeSet.value &=
                            (output->resourceType == ADDR_RSRC_TEX_3D)
                                ? Graphics11Resource3DimensionThin64KilobyteSwizzleModeMask
                                : Graphics11Block64KilobyteSwizzleModeMask;
                        break;
                    case AddrBlockThick64KB:
                        allowedSwizzleModeSet.value &= Graphics11Resource3DimensionThick64KilobyteSwizzleModeMask;
                        break;
                    case AddrBlockThin256KB:
                        allowedSwizzleModeSet.value &=
                            (output->resourceType == ADDR_RSRC_TEX_3D)
                                ? Graphics11Resource3DimensionThin256KilobyteSwizzleModeMask
                                : Graphics11Block256KilobyteSwizzleModeMask;
                        break;
                    case AddrBlockThick256KB:
                        allowedSwizzleModeSet.value &= Graphics11Resource3DimensionThick256KilobyteSwizzleModeMask;
                        break;
                    default:
                        allowedSwizzleModeSet.value = 0;
                        break;
                }
            }

            Addr2GetAllowedBlockSet(addressLibraryHandle, allowedSwizzleModeSet, output->resourceType, &allowedBlockSet);

            ADDR2_SWTYPE_SET allowedSwizzleSet = {};
            Addr2GetAllowedSwSet(addressLibraryHandle, allowedSwizzleModeSet, &allowedSwizzleSet);

            // Pick a swizzle type when more than one candidate remains.
            if ((allowedSwizzleSet.value != 0) && (isPowerOfTwo(allowedSwizzleSet.value) == false))
            {
                if (Formats::isBlockCompressed(baseSubresource->format))
                {
                    if (allowedSwizzleSet.sw_D)
                    {
                        allowedSwizzleModeSet.value &= Graphics11DisplaySwizzleModeMask;
                    }
                    else if (allowedSwizzleSet.sw_S)
                    {
                        allowedSwizzleModeSet.value &= Graphics11StandardSwizzleModeMask;
                    }
                    else
                    {
                        allowedSwizzleModeSet.value &= Graphics11RenderSwizzleModeMask;
                    }
                }
                else if (Formats::isMacroPixelPacked(baseSubresource->format))
                {
                    if (allowedSwizzleSet.sw_S)
                    {
                        allowedSwizzleModeSet.value &= Graphics11StandardSwizzleModeMask;
                    }
                    else if (allowedSwizzleSet.sw_D)
                    {
                        allowedSwizzleModeSet.value &= Graphics11DisplaySwizzleModeMask;
                    }
                    else
                    {
                        allowedSwizzleModeSet.value &= Graphics11RenderSwizzleModeMask;
                    }
                }
                else if (resourceType == ADDR_RSRC_TEX_3D)
                {
                    if (input->flags.color && allowedSwizzleSet.sw_R)
                    {
                        allowedSwizzleModeSet.value &= Graphics11RenderSwizzleModeMask;
                    }
                    else if (allowedSwizzleSet.sw_S)
                    {
                        allowedSwizzleModeSet.value &= Graphics11StandardSwizzleModeMask;
                    }
                    else if (allowedSwizzleSet.sw_D)
                    {
                        allowedSwizzleModeSet.value &= Graphics11DisplaySwizzleModeMask;
                    }
                    else
                    {
                        allowedSwizzleModeSet.value &= Graphics11ZSwizzleModeMask;
                    }
                }
                else
                {
                    if (allowedSwizzleSet.sw_R)
                    {
                        allowedSwizzleModeSet.value &= Graphics11RenderSwizzleModeMask;
                    }
                    else if (allowedSwizzleSet.sw_D)
                    {
                        allowedSwizzleModeSet.value &= Graphics11DisplaySwizzleModeMask;
                    }
                    else if (allowedSwizzleSet.sw_Z)
                    {
                        allowedSwizzleModeSet.value &= Graphics11ZSwizzleModeMask;
                    }
                }

                Addr2GetAllowedSwSet(addressLibraryHandle, allowedSwizzleModeSet, &allowedSwizzleSet);
            }

            output->swizzleMode = static_cast<AddrSwizzleMode>(calculateLog2(allowedSwizzleModeSet.value));
        }

        return addressResult;
    }

    // Selects a preferred surface setting, using the Graphics 11 candidate filtering path when enabled.
    ADDR_E_RETURNCODE AddressManager2::getPreferredSurfaceSetting(
        const SubresourceInfo *baseSubresource,
        bool newSwizzleModeDetermination,
        const ADDR2_GET_PREFERRED_SURF_SETTING_INPUT *input,
        ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const
    {
        ADDR_E_RETURNCODE addressResult = ADDR_OK;

        if (isGraphics11() && newSwizzleModeDetermination)
        {
            addressResult = Addr2GetPossibleSwizzleModes(addressLibraryHandle, input, output);
            if (addressResult == ADDR_OK)
            {
                addressResult = graphics11ChooseSwizzleMode(baseSubresource, input, output);
            }
        }
        else
        {
            addressResult = Addr2GetPreferredSurfaceSetting(addressLibraryHandle, input, output);
        }

        return addressResult;
    }

    bool AddressManager2::computePlaneSwizzleMode(
        const Image *image,
        const SubresourceInfo *baseSubresource,
        bool forFmask,
        ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const
    {
        const ImageCreateInfo &createInfo = image->getCreateInfo();
        const AddressManagerSettings &currentSettings = settings;

        ADDR2_GET_PREFERRED_SURF_SETTING_INPUT input = {};
        input.size = sizeof(input);
        input.flags = determineSurfaceFlags(*image, baseSubresource->subresourceId.plane, forFmask);
        input.resourceType = getAddressResourceType(image);
        input.format = Formats::getAddressFormat(baseSubresource->format);
        input.resourceLoction = ADDR_RSRC_LOC_UNDEF;
        input.bpp = baseSubresource->bitsPerTexel;
        input.width = createInfo.extent.width;
        input.height = createInfo.extent.height;
        input.numSlices =
            (createInfo.imageType == ImageType::Texture3d ? createInfo.extent.depth : createInfo.arraySize);
        input.numMipLevels = createInfo.mipLevels;
        input.numSamples = createInfo.samples;
        input.numFrags = createInfo.fragments;
        input.noXor = getNoXorStatus(image);
        input.memoryBudget = createInfo.imageMemoryBudget;
        input.maxAlign = static_cast<uint32_t>(std::min<uint64_t>(createInfo.maxBaseAlign, UINT32_MAX));

        // Planar YUV image arrays pad height to slice stride, which is incompatible with XOR addressing.
        if (Formats::isYuvPlanar(createInfo.format) && (input.numSlices > 1))
        {
            input.noXor = 1;
        }

        initializeTilingCapabilities(image, input.flags, &input.forbiddenBlock);

        // Allow 3D resources to expose 2D array views when requested.
        if (createInfo.imageType == ImageType::Texture3d)
        {
            input.flags.view3dAs2dArray = createInfo.flags.view3dAs2dArray;
        }

        ADDR2_SWTYPE_SET permittedSwizzleSet = {};
        if (createInfo.tilingPreference != ImageTilingPattern::Default)
        {
            permittedSwizzleSet.sw_Z = (createInfo.tilingPreference == ImageTilingPattern::Interleaved);
            permittedSwizzleSet.sw_S = (createInfo.tilingPreference == ImageTilingPattern::Standard);
            permittedSwizzleSet.sw_D = (createInfo.tilingPreference == ImageTilingPattern::XMajor);
            permittedSwizzleSet.sw_R = (createInfo.tilingPreference == ImageTilingPattern::YMajor);
        }
        else
        {
            permittedSwizzleSet.sw_Z =
                testAnyFlagSet(currentSettings.address2PreferredSwizzleTypeSet, Address2PreferredSwizzleZ);
            permittedSwizzleSet.sw_S =
                testAnyFlagSet(currentSettings.address2PreferredSwizzleTypeSet, Address2PreferredSwizzleS);
            permittedSwizzleSet.sw_D =
                testAnyFlagSet(currentSettings.address2PreferredSwizzleTypeSet, Address2PreferredSwizzleD);
            permittedSwizzleSet.sw_R =
                testAnyFlagSet(currentSettings.address2PreferredSwizzleTypeSet, Address2PreferredSwizzleR);
        }

        input.preferredSwSet = permittedSwizzleSet;

        // Avoid S swizzle modes on 8-bit-per-pixel color targets when configured.
        const bool disableStandardModes8BitsPerPixelColor =
            (image->isRenderTarget() && (input.bpp == 8) && currentSettings.address2DisableSurfaceModes8BitsPerPixelColor);

        if (disableStandardModes8BitsPerPixelColor)
        {
            input.preferredSwSet.sw_S = 0;
        }

        // Prefer D swizzle modes for non-render-target 2D 128-bit-per-pixel surfaces on Vega 10 and Vega 12.
        if ((info.isVega10() || info.isVega12()) &&
            (createInfo.imageType == ImageType::Texture2d) &&
            (image->isRenderTarget() == false) &&
            (input.bpp == 128) &&
            (isPowerOfTwo(input.preferredSwSet.value) == false))
        {
            input.preferredSwSet.sw_S = 0;
        }

        // Avoid D swizzle modes on 3D surfaces with at least 64 bits per pixel when render backend plus is present.
        if ((createInfo.imageType == ImageType::Texture3d) &&
            (input.bpp >= 64) &&
            info.hasRenderBackendPlus() &&
            ((info.isRaven() == false) && (info.isRaven2() == false)))
        {
            input.preferredSwSet.sw_D = 0;
        }

        if (isGraphics11() && (createInfo.usageFlags.vrsRateImage != 0))
        {
            input.preferredSwSet.value = 0;
            input.preferredSwSet.sw_Z = 1;
            input.preferredSwSet.sw_R = 1;
        }

        const bool newMethod = currentSettings.address2NewSwizzleModeDetermination;

        output->size = sizeof(*output);
        ADDR_E_RETURNCODE result = getPreferredSurfaceSetting(baseSubresource, newMethod, &input, output);

        if ((result != ADDR_OK) && (input.preferredSwSet.value != permittedSwizzleSet.value))
        {
            input.preferredSwSet = permittedSwizzleSet;
            result = getPreferredSurfaceSetting(baseSubresource, newMethod, &input, output);
        }

        if (result != ADDR_OK)
        {
            fprintf(stderr, "[AddressManager2] getPreferredSurfaceSetting failed: %d\n", result);
            return false;
        }

        if (isGraphics11() &&
            (createInfo.imageType == ImageType::Texture3d) &&
            testAllFlagsSet(currentSettings.noXor, NoXorForRenderTarget | NoXorOverrideLinear3d) &&
            isLinearSwizzleMode(output->swizzleMode))
        {
            output->swizzleMode = ADDR_SW_64KB_R_X;
        }

        if (isGraphics10Plus() && Formats::isMacroPixelPackedRgbOnly(createInfo.format))
        {
            output->swizzleMode = ADDR_SW_LINEAR;
        }
        else if (createInfo.tiling == ImageTiling::Standard64Kb)
        {
            output->swizzleMode = ADDR_SW_64KB_S;
        }
        else if (image->isRestrictedTiledMultiMediaSurface() && (createInfo.tiling == ImageTiling::Optimal))
        {
            if (createInfo.flags.videoReferenceOnly)
            {
                output->swizzleMode = ADDR_SW_256B_D;
            }
            else if (isGraphics11())
            {
                output->swizzleMode = (createInfo.arraySize == 1) ? ADDR_SW_64KB_D_X : ADDR_SW_64KB_D;
            }
            else if (info.isVega10() || info.isVega12() || info.isVega20())
            {
                output->swizzleMode = ADDR_SW_64KB_D;
            }
            else
            {
                output->swizzleMode = disableStandardModes8BitsPerPixelColor ? ADDR_SW_LINEAR : ADDR_SW_64KB_S;
            }
        }
        else if (image->isFlippable())
        {
            // Keep selected swizzle mode for flippable surfaces.
        }
        else if (image->isStencilPlane(baseSubresource->subresourceId.plane) && image->hasDepthPlane())
        {
            // Match the depth plane swizzle mode when a stencil plane shares a depth/stencil image.
            const SubresourceInfo *depthSubresourceInfo =
                image->getSubresourceInfo(0, baseSubresource->subresourceId.mipLevel, baseSubresource->subresourceId.arraySlice);

            if (depthSubresourceInfo != nullptr)
            {
                output->swizzleMode = depthSubresourceInfo->swizzleMode;
            }
        }

        if (createInfo.flags.view3dAs2dArray != 0)
        {
            if (isGraphics9() && (isDisplayableSwizzle(output->swizzleMode) == false))
            {
                return false;
            }
            else if (isGraphics10() &&
                     (isZSwizzle(output->swizzleMode) == false) &&
                     (isRotatedSwizzle(output->swizzleMode) == false))
            {
                return false;
            }
        }

        return true;
    }

bool AddressManager2::computeFmaskSwizzleMode(
        const Image *image,
        ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const
    {
        return computePlaneSwizzleMode(image, image->getSubresourceInfo(0, 0, 0), true, output);
    }
}
