#pragma once

#include "AMD/AmdGpuAddressManager.hpp"

namespace GPU
{
    namespace Amd
    {
        // Graphics 11 swizzle mode bitmasks for graphics11ChooseSwizzleMode.
        constexpr uint32_t Graphics11LinearSwizzleModeMask = (1u << ADDR_SW_LINEAR);
        constexpr uint32_t Graphics11Block256ByteSwizzleModeMask = (1u << ADDR_SW_256B_D);
        constexpr uint32_t Graphics11Block4KilobyteSwizzleModeMask = (1u << ADDR_SW_4KB_S) |
                                                                     (1u << ADDR_SW_4KB_D) |
                                                                     (1u << ADDR_SW_4KB_S_X) |
                                                                     (1u << ADDR_SW_4KB_D_X);

        constexpr uint32_t Graphics11Block64KilobyteSwizzleModeMask = (1u << ADDR_SW_64KB_S) |
                                                                      (1u << ADDR_SW_64KB_D) |
                                                                      (1u << ADDR_SW_64KB_S_T) |
                                                                      (1u << ADDR_SW_64KB_D_T) |
                                                                      (1u << ADDR_SW_64KB_Z_X) |
                                                                      (1u << ADDR_SW_64KB_S_X) |
                                                                      (1u << ADDR_SW_64KB_D_X) |
                                                                      (1u << ADDR_SW_64KB_R_X);

        constexpr uint32_t Graphics11Block256KilobyteSwizzleModeMask = (1u << ADDR_SW_256KB_Z_X) |
                                                                       (1u << ADDR_SW_256KB_S_X) |
                                                                       (1u << ADDR_SW_256KB_D_X) |
                                                                       (1u << ADDR_SW_256KB_R_X);

        constexpr uint32_t Graphics11ZSwizzleModeMask = (1u << ADDR_SW_64KB_Z_X) | (1u << ADDR_SW_256KB_Z_X);

        constexpr uint32_t Graphics11StandardSwizzleModeMask = (1u << ADDR_SW_4KB_S) |
                                                               (1u << ADDR_SW_64KB_S) |
                                                               (1u << ADDR_SW_64KB_S_T) |
                                                               (1u << ADDR_SW_4KB_S_X) |
                                                               (1u << ADDR_SW_4KB_S_X) |
                                                               (1u << ADDR_SW_256KB_S_X);

        constexpr uint32_t Graphics11DisplaySwizzleModeMask = (1u << ADDR_SW_256B_D) |
                                                              (1u << ADDR_SW_4KB_D) |
                                                              (1u << ADDR_SW_64KB_D) |
                                                              (1u << ADDR_SW_64KB_D_T) |
                                                              (1u << ADDR_SW_4KB_D_X) |
                                                              (1u << ADDR_SW_4KB_D_X) |
                                                              (1u << ADDR_SW_256KB_D_X);

        constexpr uint32_t Graphics11RenderSwizzleModeMask = (1u << ADDR_SW_64KB_R_X) | (1u << ADDR_SW_256KB_R_X);
        constexpr uint32_t Graphics11XSwizzleModeMask = (1u << ADDR_SW_4KB_S_X) |
                                                        (1u << ADDR_SW_4KB_D_X) |
                                                        (1u << ADDR_SW_64KB_Z_X) |
                                                        (1u << ADDR_SW_64KB_S_X) |
                                                        (1u << ADDR_SW_64KB_D_X) |
                                                        (1u << ADDR_SW_64KB_R_X) |
                                                        Graphics11Block256KilobyteSwizzleModeMask;

        constexpr uint32_t Graphics11TSwizzleModeMask = (1u << ADDR_SW_64KB_S_T) | (1u << ADDR_SW_64KB_D_T);
        constexpr uint32_t Graphics11XorSwizzleModeMask = Graphics11XSwizzleModeMask | Graphics11TSwizzleModeMask;

        constexpr uint32_t Graphics11Resource3DimensionSwizzleModeMask = Graphics11LinearSwizzleModeMask |
                                                                         Graphics11StandardSwizzleModeMask |
                                                                         Graphics11ZSwizzleModeMask |
                                                                         Graphics11RenderSwizzleModeMask |
                                                                         (1u << ADDR_SW_64KB_D_X) |
                                                                         (1u << ADDR_SW_256KB_D_X);

        constexpr uint32_t Graphics11Resource3DimensionThin64KilobyteSwizzleModeMask =
            (1u << ADDR_SW_64KB_Z_X) | (1u << ADDR_SW_64KB_R_X);
        constexpr uint32_t Graphics11Resource3DimensionThin256KilobyteSwizzleModeMask =
            (1u << ADDR_SW_256KB_Z_X) | (1u << ADDR_SW_256KB_R_X);
        constexpr uint32_t Graphics11Resource3DimensionThinSwizzleModeMask =
            Graphics11Resource3DimensionThin64KilobyteSwizzleModeMask |
            Graphics11Resource3DimensionThin256KilobyteSwizzleModeMask;

        constexpr uint32_t Graphics11Resource3DimensionThickSwizzleModeMask =
            Graphics11Resource3DimensionSwizzleModeMask &
            ~(Graphics11Resource3DimensionThinSwizzleModeMask | Graphics11LinearSwizzleModeMask);

        constexpr uint32_t Graphics11Resource3DimensionThick4KilobyteSwizzleModeMask =
            Graphics11Resource3DimensionThickSwizzleModeMask & Graphics11Block4KilobyteSwizzleModeMask;
        constexpr uint32_t Graphics11Resource3DimensionThick64KilobyteSwizzleModeMask =
            Graphics11Resource3DimensionThickSwizzleModeMask & Graphics11Block64KilobyteSwizzleModeMask;
        constexpr uint32_t Graphics11Resource3DimensionThick256KilobyteSwizzleModeMask =
            Graphics11Resource3DimensionThickSwizzleModeMask & Graphics11Block256KilobyteSwizzleModeMask;

        // Multi-generation AddressManager2 supporting Graphics 9, Graphics 10, and Graphics 11.
        class AddressManager2 : public AddressManager
        {
        public:
            bool initializeSubresourcesForImage(
                Image *image,
                uint64_t *gpuMemorySize,
                uint64_t *gpuMemoryAlignment,
                ImageMemoryLayout *memoryLayout,
                SubresourceInfo *subresourceInfoList,
                TileInfo *subresourceTileInfoList) const override;

            uint32_t getBlockSize(AddrSwizzleMode swizzleMode) const override;
            bool isThin(AddrSwizzleMode swizzleMode) const override;
            uint32_t getHardwareSwizzleMode(AddrSwizzleMode swizzleMode) const override;

            uint32_t getTileInfoStride() const override
            {
                return sizeof(TileInfo);
            }

            // Architecture-specific swizzle mode and layout routines.
            void address2InitializeSubresourceInfoGraphics9(
                Image *image,
                SubresourceInfo *subresourceInfoList,
                TileInfo *subresourceTileInfoList,
                uint64_t *gpuMemorySize) const;

            void address2InitializeSubresourceInfoGraphics10(
                Image *image,
                SubresourceInfo *subresourceInfoList,
                TileInfo *subresourceTileInfoList,
                uint64_t *gpuMemorySize) const;

            ADDR_E_RETURNCODE graphics11ChooseSwizzleMode(
                const SubresourceInfo *baseSubresource,
                const ADDR2_GET_PREFERRED_SURF_SETTING_INPUT *input,
                ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const;

            ADDR_E_RETURNCODE getPreferredSurfaceSetting(
                const SubresourceInfo *baseSubresource,
                bool newSwizzleModeDetermination,
                const ADDR2_GET_PREFERRED_SURF_SETTING_INPUT *input,
                ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const;

            // Universal AddressManager2 helpers.
            static bool isLinearSwizzleMode(AddrSwizzleMode swizzleMode);
            static bool isStandardSwizzle(AddrSwizzleMode swizzleMode);
            static bool is256ByteSwizzle(AddrSwizzleMode swizzleMode);
            static bool isZSwizzle(AddrSwizzleMode swizzleMode);
            static bool isDisplayableSwizzle(AddrSwizzleMode swizzleMode);
            static bool isRotatedSwizzle(AddrSwizzleMode swizzleMode);
            static bool isXorSwizzle(AddrSwizzleMode swizzleMode);
            static AddrSwType getSwizzleType(AddrSwizzleMode swizzleMode);
            static AddrSwType getMicroSwizzle(AddrSwizzleMode swizzleMode);
            static bool isNonBlockCompressedViewCompatible(AddrSwizzleMode swizzleMode, ImageType imageType);
            static uint32_t calculateElementPitch(const ADDR2_COMPUTE_SURFACE_INFO_OUTPUT *addressOutput);
            static AddrResourceType getAddressResourceType(const Image *image);
            static bool isValidToOverride(AddrSwizzleMode primarySwizzleMode, ADDR2_SWMODE_SET validSwizzleModeSet);

            ADDR2_SURFACE_FLAGS determineSurfaceFlags(const Image &image, uint32_t plane, bool forFmask) const;
            void initializeTilingCapabilities(
                const Image *image,
                ADDR2_SURFACE_FLAGS surfaceFlags,
                ADDR2_BLOCK_SET *blockSettings) const;
            uint32_t getNoXorStatus(const Image *image) const;

            bool computePlaneSwizzleMode(
                const Image *image,
                const SubresourceInfo *baseSubresource,
                bool forFmask,
                ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const;

            bool computeFmaskSwizzleMode(
                const Image *image,
                ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT *output) const;

            bool computeAlignedPlaneDimensions(
                Image *image,
                SubresourceInfo *baseSubresource,
                TileInfo *baseTileInfo,
                AddrSwizzleMode swizzleMode,
                ADDR2_COMPUTE_SURFACE_INFO_OUTPUT *output,
                ADDR2_MIP_INFO *mipInfo) const;

            bool initializeSubresourceInfo(
                Image *image,
                SubresourceInfo *subresourceInfo,
                TileInfo *tileInfo,
                const ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT &surfaceSetting,
                const ADDR2_COMPUTE_SURFACE_INFO_OUTPUT &surfaceInfo) const;

            void buildTileToken(SubresourceInfo *subresourceInfo, AddrSwizzleMode swizzleMode) const;

            uint32_t getStereoRightEyePipeBankXor(
                const Image &image,
                const SubresourceInfo *subresourceInfo,
                const ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT &surfaceSetting,
                uint32_t basePipeBankXor) const;

            void computeTilesInMipTail(
                const Image &image,
                uint32_t plane,
                uint32_t *tilesInMipTail) const;

            static uint32_t getNumberAddressLibrary3DimensionalSlices(
                const Image *image,
                const ADDR2_GET_PREFERRED_SURF_SETTING_OUTPUT &surfaceSetting,
                const ADDR2_COMPUTE_SURFACE_INFO_OUTPUT &surfaceInfoOutput);

        private:
            uint32_t variableBlockSize = 65536;
        };
    }
}