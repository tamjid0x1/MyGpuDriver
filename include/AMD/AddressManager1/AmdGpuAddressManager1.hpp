#pragma once

#include "AMD/AmdGpuAddressManager.hpp"

namespace GPU
{
    namespace Amd
    {
        // Legacy address manager for Graphics 6 through Graphics 8. Uses the Address Library 1 API.
        class AddressManager1 : public AddressManager
        {
        public:
            static constexpr int32_t TileIndexUnused = -1;

            // Bitfield of capabilities to control supported tiling modes.
            union TilingCapabilities
            {
                struct
                {
                    uint32_t tile1DimensionThin1 : 1;
                    uint32_t tile1DimensionThick : 1;
                    uint32_t tile2DimensionThin1 : 1;
                    uint32_t tile2DimensionThick : 1;
                    uint32_t tile2DimensionExtraThick : 1;
                    uint32_t tile3DimensionThin1 : 1;
                    uint32_t tile3DimensionThick : 1;
                    uint32_t tile3DimensionExtraThick : 1;
                    uint32_t tilePartiallyResidentThin1 : 1;
                    uint32_t reserved : 23;
                };
                uint32_t value = 0;
            };

            // Unique image tile token.
            union TileToken
            {
                struct
                {
                    uint32_t tileMode : 5;
                    uint32_t bankHeight : 2;
                    uint32_t bankWidth : 2;
                    uint32_t banks : 2;
                    uint32_t macroAspectRatio : 2;
                    uint32_t tileType : 3;
                    uint32_t tileSplitBytes : 3;
                    uint32_t elementSize : 3;
                    uint32_t reserved : 10;
                } bits;
                uint32_t allBits = 0;
            };

            // Tiling information structure.
            struct TileInfo
            {
                int32_t tileIndex = TileIndexUnused;
                int32_t macroModeIndex = TileIndexUnused;
                bool childMipmapsNeedPartiallyResidentTileIndex = false;

                uint32_t tileMode = 0;
                uint32_t tileType = 0;

                uint32_t banks = 0;
                uint32_t bankWidth = 0;
                uint32_t bankHeight = 0;
                uint32_t macroAspectRatio = 0;
                uint32_t tileSplitBytes = 0;
                uint32_t pipeConfig = 0;

                uint32_t tileSwizzle = 0;
            };

            bool initializeSubresourcesForImage(
                Image *image,
                uint64_t *gpuMemorySize,
                uint64_t *gpuMemoryAlignment,
                ImageMemoryLayout *memoryLayout,
                SubresourceInfo *subresourceInfoList,
                ::GPU::Amd::TileInfo *subresourceTileInfoList) const override;

            uint32_t getBlockSize(AddrSwizzleMode /*swizzleMode*/) const override
            {
                return 0;
            }

            bool isThin(AddrSwizzleMode /*swizzleMode*/) const override
            {
                return false;
            }

            uint32_t getHardwareSwizzleMode(AddrSwizzleMode /*swizzleMode*/) const override
            {
                return 0;
            }

            uint32_t getTileInfoStride() const override
            {
                return sizeof(TileInfo) + sizeof(TilingCapabilities);
            }

            // Returns the AddressManager1 tile information for a subresource stored in the Image's raw tile-information list.
            static const TileInfo *getTileInfo(const Image &image, uint32_t subresourceIndex);

        private:
            ADDR_SURFACE_FLAGS initializeSurfaceInfoFlags(const Image &image, uint32_t subresourceIndex) const;
            AddrTileMode chooseTileMode(const Image &image, uint32_t subresourceIndex) const;
            void buildTileToken(SubresourceInfo *subresourceInfo, const TileInfo *tileInfo) const;
        };
    }
}