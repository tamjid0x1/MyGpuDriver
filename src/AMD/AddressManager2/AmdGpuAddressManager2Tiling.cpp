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
    ADDR2_SURFACE_FLAGS AddressManager2::determineSurfaceFlags(const Image &image, uint32_t plane, bool forFmask) const
    {
        ADDR2_SURFACE_FLAGS flags = {};
        const ImageCreateInfo &createInfo = image.getCreateInfo();
        const bool isDepthStencilTarget = (createInfo.usageFlags.depthStencil != 0);

        if (forFmask)
        {
            flags.fmask = 1;
        }
        else if (image.isStencilPlane(plane))
        {
            flags.stencil = isDepthStencilTarget ? 1 : 0;
        }
        else if (image.isDepthPlane(plane))
        {
            flags.depth = isDepthStencilTarget ? 1 : 0;
        }
        else if (image.isColorPlane(plane))
        {
            flags.color = 1;
        }
        else if (Formats::isYuv(createInfo.format))
        {
            if (createInfo.usageFlags.colorTarget != 0)
            {
                flags.color = 1;
            }
        }

        // Keep texture enabled even for color or depth/stencil targets because they may be bound as shader resources.
        if (Formats::isBlockCompressed(createInfo.format) && (createInfo.tiling == ImageTiling::Linear))
        {
            // Linear block-compressed surfaces are staging-only and do not set texture.
        }
        else
        {
            if (Formats::isBlockCompressed(createInfo.format))
            {
                flags.color = 0;
            }
            flags.texture = 1;
        }

        flags.interleaved = Formats::isYuv(createInfo.format) ? 1 : 0;

        flags.display = (createInfo.flags.flippable ||
                         image.isPrivateScreenPresent() ||
                         image.isTurboSyncSurface() ||
                         createInfo.flags.pipSwapChain)
                            ? 1
                            : 0;

        // Graphics 10 and later do not support partially resident texture synonyms for depth or multi-sampled surfaces.
        if (isGraphics10Plus() && ((flags.depth == 1) || (createInfo.samples > 1)))
        {
            flags.prt = 0;
        }
        else
        {
            flags.prt = createInfo.flags.prt ? 1 : 0;
        }

        flags.needEquation = ((getAddressResourceType(&image) != ADDR_RSRC_TEX_1D) &&
                              ((createInfo.flags.needSwizzleEquations != 0) ||
                               (createInfo.tiling != ImageTiling::Linear)))
                                 ? 1
                                 : 0;

        flags.qbStereo = createInfo.flags.stereo ? 1 : 0;

        if (image.isShared() == false)
        {
            if (image.isRestrictedTiledMultiMediaSurface() == false)
            {
                if (createInfo.tilingOptimizationMode == TilingOptimizationMode::Balanced)
                {
                    flags.opt4space = 1;
                }
                else if (createInfo.tilingOptimizationMode == TilingOptimizationMode::OptimizeForSpace)
                {
                    flags.minimizeAlign = 1;
                }
            }
        }

        return flags;
    }

    void AddressManager2::initializeTilingCapabilities(
        const Image *image,
        ADDR2_SURFACE_FLAGS surfaceFlags,
        ADDR2_BLOCK_SET *blockSettings) const
    {
        const AddressManagerSettings &currentSettings = settings;
        const ImageCreateInfo &createInfo = image->getCreateInfo();
        const bool isRenderTarget = image->isRenderTarget();
        const bool isDepthStencil = image->isDepthStencilTarget();

        const bool variableSwizzleDefault =
            currentSettings.address2UseVariableSwizzleMode == Address2UseVariableSwizzleDefault;
        const bool variableSwizzleFull =
            testAnyFlagSet(currentSettings.address2UseVariableSwizzleMode, Address2UseVariableSwizzleFull);
        const bool variableSwizzleRenderTarget1xAntiAliasing =
            testAnyFlagSet(currentSettings.address2UseVariableSwizzleMode, Address2UseVariableSwizzleRt1xAa);
        const bool variableSwizzleDepthStencil1xAntiAliasing =
            testAnyFlagSet(currentSettings.address2UseVariableSwizzleMode, Address2UseVariableSwizzleDs1xAa);
        const bool variableSwizzleRenderTargetMultiSample =
            testAnyFlagSet(currentSettings.address2UseVariableSwizzleMode, Address2UseVariableSwizzleRtMsaa);
        const bool variableSwizzleDepthStencilMultiSample =
            testAnyFlagSet(currentSettings.address2UseVariableSwizzleMode, Address2UseVariableSwizzleDsMsaa);
        const bool variableSwizzleNotRenderTargetOrDepthStencil =
            testAnyFlagSet(currentSettings.address2UseVariableSwizzleMode, Address2UseVariableSwizzleNotRtOrDs);

        blockSettings->value = 0;
        if (isGraphics11())
        {
            if (createInfo.flags.enable256KBSwizzleModes)
            {
                // Leave 256-kilobyte swizzle modes enabled when requested.
            }
            else
            {
                blockSettings->gfx11.thin256KB = 1;
                blockSettings->gfx11.thick256KB = 1;
            }
        }
        else
        {
            blockSettings->var = 1;
        }

        blockSettings->micro = currentSettings.address2Disable256ByteSwizzleMode;

        if ((createInfo.tiling == ImageTiling::Linear) ||
            (Formats::isYuv(createInfo.format) && (image->isRestrictedTiledMultiMediaSurface() == false)))
        {
            blockSettings->micro = 1;
            blockSettings->macroThin4KB = 1;
            blockSettings->macroThick4KB = 1;
            blockSettings->macroThin64KB = 1;
            blockSettings->macroThick64KB = 1;

            if (isGraphics11())
            {
                blockSettings->gfx11.thin256KB = 1;
                blockSettings->gfx11.thick256KB = 1;
            }
        }
        else if (createInfo.flags.prt)
        {
            blockSettings->micro = 1;
            blockSettings->macroThin4KB = 1;
            blockSettings->macroThick4KB = 1;
            blockSettings->linear = 1;
            if (isGraphics11())
            {
                blockSettings->gfx11.thin256KB = 1;
                blockSettings->gfx11.thick256KB = 1;
            }
        }
        else if ((surfaceFlags.display == 0) &&
                 (variableSwizzleFull ||
                  (variableSwizzleRenderTarget1xAntiAliasing && isRenderTarget && (createInfo.samples == 1)) ||
                  (variableSwizzleDepthStencil1xAntiAliasing && isDepthStencil && (createInfo.samples == 1)) ||
                  (variableSwizzleRenderTargetMultiSample && isRenderTarget && (createInfo.samples > 1)) ||
                  (variableSwizzleDepthStencilMultiSample && isDepthStencil && (createInfo.samples > 1)) ||
                  (variableSwizzleNotRenderTargetOrDepthStencil &&
                   (isDepthStencil == false) &&
                   (isRenderTarget == false))))
        {
            blockSettings->var = 0;
        }
        else
        {
            if (variableSwizzleDefault ||
                variableSwizzleFull ||
                (variableSwizzleRenderTarget1xAntiAliasing && isRenderTarget && (createInfo.samples == 1)) ||
                (variableSwizzleDepthStencil1xAntiAliasing && isDepthStencil && (createInfo.samples == 1)) ||
                (variableSwizzleRenderTargetMultiSample && isRenderTarget && (createInfo.samples > 1)) ||
                (variableSwizzleDepthStencilMultiSample && isDepthStencil && (createInfo.samples > 1)) ||
                (variableSwizzleNotRenderTargetOrDepthStencil &&
                 (isDepthStencil == false) &&
                 (isRenderTarget == false)))
            {
                blockSettings->var = 0;
            }

            blockSettings->linear = 0;
            blockSettings->macroThin4KB = 0;
            blockSettings->macroThick4KB = 0;

            const uint32_t disable4KilobyteSwizzleMode = currentSettings.address2Disable4KilobyteSwizzleMode;
            const ImageType imageType = createInfo.imageType;

            const bool disable1Dimension =
                ((imageType == ImageType::Texture1d) &&
                 testAnyFlagSet(disable4KilobyteSwizzleMode, Address2Disable4KilobyteSwizzleColor1D));
            const bool disable2Dimension =
                ((imageType == ImageType::Texture2d) &&
                 testAnyFlagSet(disable4KilobyteSwizzleMode, Address2Disable4KilobyteSwizzleColor2D));
            const bool disable3Dimension =
                ((imageType == ImageType::Texture3d) &&
                 testAnyFlagSet(disable4KilobyteSwizzleMode, Address2Disable4KilobyteSwizzleColor3D));

            if ((isDepthStencil &&
                 testAnyFlagSet(disable4KilobyteSwizzleMode, Address2Disable4KilobyteSwizzleDepth)) ||
                (isRenderTarget && (disable1Dimension || disable2Dimension || disable3Dimension)))
            {
                blockSettings->macroThin4KB = 1;
                blockSettings->macroThick4KB = 1;
            }
        }

        if (isGraphics11() && (createInfo.usageFlags.vrsRateImage != 0))
        {
            blockSettings->linear = 1;
            blockSettings->micro = 1;
            blockSettings->macroThin4KB = 1;
            blockSettings->gfx11.thin256KB = 1;
        }

        if (isGraphics10Plus() &&
            (createInfo.tiling == ImageTiling::Optimal) &&
            Formats::isYuvPlanar(createInfo.format))
        {
            blockSettings->macroThin64KB = 0;
            blockSettings->macroThick64KB = 0;
        }
    }

    uint32_t AddressManager2::getNoXorStatus(const Image *image) const
    {
        uint32_t noXorStatus = 0;

        if (isGraphics11())
        {
            if ((image->isDepthStencilTarget() == false) && (image->getCreateInfo().samples == 1))
            {
                if (image->isRenderTarget() && testAnyFlagSet(settings.noXor, NoXorForRenderTarget))
                {
                    noXorStatus = 1;
                }
                else if (image->isShaderReadable() && testAnyFlagSet(settings.noXor, NoXorForTexture))
                {
                    noXorStatus = 1;
                }
            }
        }

        return noXorStatus;
    }
}
