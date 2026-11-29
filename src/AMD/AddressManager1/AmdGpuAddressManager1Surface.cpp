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
    const AddressManager1::TileInfo *AddressManager1::getTileInfo(
        const Image &image,
        uint32_t subresourceIndex)
    {
        return reinterpret_cast<const TileInfo *>(image.getTileInfoRawByIndex(subresourceIndex));
    }

    ADDR_SURFACE_FLAGS AddressManager1::initializeSurfaceInfoFlags(const Image &image, uint32_t subresourceIndex) const
    {
        const ImageCreateInfo &createInfo = image.getCreateInfo();
        const SubresourceInfo *subresourceInfo = image.getSubresourceInfoByIndex(subresourceIndex);

        ADDR_SURFACE_FLAGS flags = {};

        if (image.isDepthStencilTarget())
        {
            if (image.isStencilPlane(subresourceInfo->subresourceId.plane))
            {
                flags.stencil = 1;
            }
            else if (image.isDepthPlane(subresourceInfo->subresourceId.plane))
            {
                flags.depth = 1;
                flags.noStencil = (image.getNumPlanes() == 1) ? 1 : 0;
            }
        }
        else
        {
            flags.color = 1;
        }

        flags.texture = 1;
        flags.interleaved = Formats::isYuv(createInfo.format);
        flags.volume = (createInfo.imageType == ImageType::Texture3d);
        flags.pow2Pad = (createInfo.mipLevels > 1);
        flags.display = createInfo.flags.flippable | createInfo.flags.pipSwapChain;

        if (image.isShared() == false)
        {
            flags.needEquation = createInfo.flags.needSwizzleEquations;

            if (image.isRestrictedTiledMultiMediaSurface() == false)
            {
                if (createInfo.tilingOptimizationMode == TilingOptimizationMode::Balanced)
                {
                    flags.opt4Space = 1;
                }
                else if (createInfo.tilingOptimizationMode == TilingOptimizationMode::OptimizeForSpace)
                {
                    flags.minimizeAlignment = 1;
                }
            }
        }

        flags.preferEquation = createInfo.flags.preferSwizzleEquations;
        flags.prt = (createInfo.flags.prt != 0) || getTileInfo(image, 0)->childMipmapsNeedPartiallyResidentTileIndex;
        flags.qbStereo = createInfo.flags.stereo;

        return flags;
    }

    AddrTileMode AddressManager1::chooseTileMode(const Image &image, uint32_t subresourceIndex) const
    {
        const ImageCreateInfo *const createInfo = &image.getCreateInfo();
        const SubresourceInfo *const subresourceInfo = image.getSubresourceInfoByIndex(subresourceIndex);
        const TilingCapabilities *const tileCapabilities = reinterpret_cast<const TilingCapabilities *>(
            reinterpret_cast<const TileInfo *>(image.getTileInfoRawByIndex(subresourceIndex)) + 1);

        AddrTileMode tileMode = ADDR_TM_LINEAR_ALIGNED;

        if (createInfo->imageType == ImageType::Texture1d)
        {
            tileMode = image.isDepthStencilTarget() ? ADDR_TM_1D_TILED_THIN1 : ADDR_TM_LINEAR_ALIGNED;
        }
        else if (createInfo->imageType == ImageType::Texture2d)
        {
            if (createInfo->flags.prt == 1)
            {
                if (tileCapabilities->tilePartiallyResidentThin1 == 1)
                {
                    tileMode = ADDR_TM_PRT_TILED_THIN1;
                }
                else if (tileCapabilities->tile2DimensionThin1 == 1)
                {
                    tileMode = ADDR_TM_2D_TILED_THIN1;
                }
            }
            else if (createInfo->samples > 1)
            {
                if (tileCapabilities->tile2DimensionThin1 == 1)
                {
                    tileMode = ADDR_TM_2D_TILED_THIN1;
                }
            }
            else
            {
                if (tileCapabilities->tile2DimensionThin1 == 1)
                {
                    tileMode = ADDR_TM_2D_TILED_THIN1;
                }
                else if (tileCapabilities->tilePartiallyResidentThin1 == 1)
                {
                    tileMode = ADDR_TM_PRT_TILED_THIN1;
                }
                else if (tileCapabilities->tile1DimensionThin1 == 1)
                {
                    tileMode = ADDR_TM_1D_TILED_THIN1;
                }
            }
        }
        else
        {
            const bool macroPixelPacked = Formats::isMacroPixelPacked(subresourceInfo->format);

            if ((subresourceInfo->bitsPerTexel <= 64) &&
                (createInfo->extent.depth >= 8) &&
                (tileCapabilities->tile2DimensionExtraThick == 1) &&
                (createInfo->flags.prt == 0) &&
                (image.isRenderTarget() == false) &&
                (macroPixelPacked == false))
            {
                tileMode = ADDR_TM_2D_TILED_XTHICK;
            }
            else if ((createInfo->extent.depth >= 4) &&
                     (tileCapabilities->tile2DimensionThick == 1) &&
                     (macroPixelPacked == false))
            {
                tileMode = ADDR_TM_2D_TILED_THICK;
            }
            else if ((tileCapabilities->tile1DimensionThick == 1) && (macroPixelPacked == false))
            {
                tileMode = ADDR_TM_1D_TILED_THICK;
            }
            else if (tileCapabilities->tile2DimensionThin1 == 1)
            {
                tileMode = ADDR_TM_2D_TILED_THIN1;
            }
            else if (tileCapabilities->tile1DimensionThin1 == 1)
            {
                tileMode = ADDR_TM_1D_TILED_THIN1;
            }

            if (createInfo->flags.prt == 1)
            {
                const bool degradeThickTile = (subresourceInfo->bitsPerTexel >= 64);

                switch (tileMode)
                {
                case ADDR_TM_1D_TILED_THIN1:
                    tileMode = ADDR_TM_PRT_TILED_THIN1;
                    break;
                case ADDR_TM_1D_TILED_THICK:
                    tileMode = degradeThickTile ? ADDR_TM_PRT_TILED_THIN1 : ADDR_TM_PRT_TILED_THICK;
                    break;
                case ADDR_TM_2D_TILED_THIN1:
                    tileMode = ADDR_TM_PRT_2D_TILED_THIN1;
                    break;
                case ADDR_TM_2D_TILED_THICK:
                    tileMode = degradeThickTile ? ADDR_TM_PRT_2D_TILED_THIN1 : ADDR_TM_PRT_2D_TILED_THICK;
                    break;
                case ADDR_TM_3D_TILED_THIN1:
                    tileMode = ADDR_TM_PRT_3D_TILED_THIN1;
                    break;
                case ADDR_TM_3D_TILED_THICK:
                    tileMode = degradeThickTile ? ADDR_TM_PRT_3D_TILED_THIN1 : ADDR_TM_PRT_3D_TILED_THICK;
                    break;
                default:
                    break;
                }
            }
        }

        return tileMode;
    }

    // Builds the tile token used to check copy compatibility between two tiled images.
    void AddressManager1::buildTileToken(SubresourceInfo *subresourceInfo, const TileInfo *tileInfoEntry) const
    {
        ::GPU::Amd::TileToken token = {};

        token.bits.elementSize = calculateLog2(std::max(1u, subresourceInfo->bitsPerTexel >> 3));
        token.bits.swizzleMode = tileInfoEntry->tileType & 0x7;

        subresourceInfo->tileToken = token;
    }
}
