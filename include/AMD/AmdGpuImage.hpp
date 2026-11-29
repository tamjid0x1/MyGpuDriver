#pragma once

#include "AMD/AmdGpuFormat.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include "addrinterface.h"

#include <cstdint>
#include <algorithm>

namespace GPU
{
    namespace Amd
    {
        class Device;
        class AddressManager;

        // Maximum number of mip levels supported.
        static constexpr uint32_t maxImageMipLevels = 15;

        // 3D extent.
        struct Extent3d
        {
            uint32_t width = 1;
            uint32_t height = 1;
            uint32_t depth = 1;
        };

        // 3D offset.
        struct Offset3d
        {
            int32_t x = 0;
            int32_t y = 0;
            int32_t z = 0;
        };

        // Subresource identifier.
        struct SubresourceId
        {
            uint32_t plane = 0;
            uint32_t mipLevel = 0;
            uint32_t arraySlice = 0;
        };

        // Image dimensionality.
        enum class ImageType : uint32_t
        {
            Texture1d = 0,
            Texture2d = 1,
            Texture3d = 2
        };

        // Pixel layout control.
        enum class ImageTiling : uint32_t
        {
            Linear = 0,
            Optimal = 1,
            Standard64Kb = 2
        };

        // Tiling optimization hint.
        enum class TilingOptimizationMode : uint32_t
        {
            Balanced = 0,
            OptimizeForSpace = 1,
            OptimizeForSpeed = 2,
            Count
        };

        // Tiling pattern preference.
        enum class ImageTilingPattern : uint32_t
        {
            Default = 0,
            Standard = 1,
            Interleaved = 2,
            XMajor = 3,
            YMajor = 4
        };

        // Usage flags.
        union ImageUsageFlags
        {
            struct
            {
                uint32_t shaderRead : 1;
                uint32_t shaderWrite : 1;
                uint32_t resolveSrc : 1;
                uint32_t resolveDst : 1;
                uint32_t colorTarget : 1;
                uint32_t depthStencil : 1;
                uint32_t videoDecoder : 1;
                uint32_t videoEncode : 1;
                uint32_t vrsRateImage : 1;
                uint32_t reserved : 23;
            };
            uint32_t allBits = 0;
        };

        // Creation flags.
        union ImageCreateFlags
        {
            struct
            {
                uint32_t prt : 1;
                uint32_t flippable : 1;
                uint32_t presentable : 1;
                uint32_t stereo : 1;
                uint32_t dxgiStereo : 1;
                uint32_t view3dAs2dArray : 1;
                uint32_t needSwizzleEquations : 1;
                uint32_t preferSwizzleEquations : 1;
                uint32_t optimizeForSpace : 1;
                uint32_t minimizeAlignment : 1;
                uint32_t videoReferenceOnly : 1;
                uint32_t enable256KBSwizzleModes : 1;
                uint32_t pipSwapChain : 1;
                uint32_t shared : 1;
                uint32_t privateScreen : 1;
                uint32_t turboSync : 1;
                uint32_t restrictedTiledMultimedia : 1;
                uint32_t reserved : 15;
            };
            uint32_t allBits = 0;
        };

        // Image creation info.
        struct ImageCreateInfo
        {
            ImageType imageType = ImageType::Texture2d;
            ChannelNumberFormat format = ChannelNumberFormat::X8Y8Z8W8_Unorm;
            Extent3d extent = {1, 1, 1};
            uint32_t mipLevels = 1;
            uint32_t arraySize = 1;
            uint32_t samples = 1;
            uint32_t fragments = 1;
            ImageTiling tiling = ImageTiling::Linear;
            ImageTilingPattern tilingPreference = ImageTilingPattern::Default;
            TilingOptimizationMode tilingOptimizationMode = TilingOptimizationMode::OptimizeForSpeed;
            ImageUsageFlags usageFlags = {};
            ImageCreateFlags flags = {};

            uint64_t maxBaseAlign = 0;
            double imageMemoryBudget = 0.0;
            uint64_t rowPitch = 0;
            uint64_t depthPitch = 0;

            // For backwards compatibility with convenience callers
            uint32_t width() const { return extent.width; }
            uint32_t height() const { return extent.height; }
            uint32_t depth() const { return extent.depth; }
        };

        // CPU-accessible layout of a subresource.
        struct SubresourceLayout
        {
            uint64_t offset;
            uint64_t size;
            uint64_t rowPitch;
            uint64_t depthPitch;
            uint32_t paddedWidth;
            uint32_t paddedHeight;
        };

        // Tile token.
        union TileToken
        {
            struct
            {
                uint32_t elementSize : 3; // Log2 of bytes per element
                uint32_t swizzleMode : 3; // AddrSwType
                uint32_t reserved : 26;
            } bits;
            uint32_t allBits = 0;
        };

        // Tiling info structure.
        struct TileInfo
        {
            uint64_t backingStoreOffset = 0;
            uint32_t pipeBankXor = 0;
            uint32_t elementPitch = 0;
            bool mip0InMipTail = false;
            uint64_t mipTailMask = 0;
        };

        // Swizzle equation index sentinels.
        constexpr uint8_t invalidSwizzleEquationIndex = 0xFF;
        constexpr uint8_t linearSwizzleEquationIndex = 0xFE;

        // Detailed subresource info.
        struct SubresourceInfo
        {
            SubresourceId subresourceId;
            ChannelNumberFormat format = ChannelNumberFormat::Undefined;
            uint32_t bitsPerTexel = 0;
            Extent3d extentTexels = {};
            Extent3d extentElements = {};
            Extent3d actualExtentTexels = {};
            Extent3d actualExtentElements = {};
            uint32_t actualArraySize = 1;

            uint64_t size = 0;
            uint64_t offset = 0;
            uint64_t baseAlign = 0;
            uint64_t rowPitch = 0;
            uint64_t depthPitch = 0;
            Extent3d blockSize = {};

            TileToken tileToken = {};
            AddrSwizzleMode swizzleMode = ADDR_SW_LINEAR;
            Offset3d mipTailCoord = {};
            uint8_t swizzleEquationIndex = 0xFF;
            uint64_t swizzleOffset = 0;

            ADDR2_COMPUTE_SURFACE_INFO_OUTPUT addressOutput = {};
        };

        // Swizzle-equation / PRT / stereo layout metadata.
        struct ImageMemoryLayout
        {
            uint64_t dataSize = 0;
            uint64_t dataAlignment = 0;

            uint8_t swizzleEquationIndices[2] = {invalidSwizzleEquationIndex, invalidSwizzleEquationIndex};
            uint8_t swizzleEquationTransitionMip = 0;
            uint8_t swizzleEquationTransitionPlane = 0;

            uint32_t prtTileWidth = 0;
            uint32_t prtTileHeight = 0;
            uint32_t prtTileDepth = 0;
            uint32_t prtMinPackedLod = 0;
            uint32_t prtMipTailTileCount = 0;
            uint32_t stereoLineOffset = 0;
        };

        // Represents a GPU image resource.
        class Image
        {
        public:
            // Initializes subresource metadata through AddressManager. Does not allocate GPU memory.
            bool init(const AddressManager &addressManager, const ImageCreateInfo &info);
            void destroy();

            // Binds externally allocated GPU memory buffer.
            void bindMemory(Buffer *bufferObject, uint64_t offset = 0);

            // Allocates backing GPU memory and binds it in one call.
            bool createAndBind(Device &device, const AddressManager &addressManager,
                               const ImageCreateInfo &info, BufferDomain domain);

            // Queries
            const SubresourceInfo *getSubresourceInfo(const SubresourceId &subresource) const;
            const SubresourceInfo *getSubresourceInfo(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice = 0) const;
            const SubresourceInfo *getSubresourceInfoByIndex(uint32_t index) const;

            const TileInfo *getTileInfo(const SubresourceId &subresource) const;
            const TileInfo *getTileInfo(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice = 0) const;

            // Raw (architecture-specific) tile-info access. AddressManager1 stores its own TileInfo layout.
            void *getTileInfoRaw(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice = 0) const;
            void *getTileInfoRawByIndex(uint32_t index) const;

            SubresourceLayout getSubresourceLayout(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice = 0) const;
            uint64_t getSubresourceBaseAddress(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice = 0) const;

            uint32_t calculateSubresourceId(const SubresourceId &subresource) const;
            uint32_t calculateSubresourceId(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const;

            bool isDepthPlane(uint32_t plane) const;
            bool isStencilPlane(uint32_t plane) const;
            bool isColorPlane(uint32_t plane) const;
            bool hasDepthPlane() const { return Formats::hasDepthPlane(createInfo.format); }

            // Resource-usage predicates used by AddressManager2.
            bool isRenderTarget() const { return createInfo.usageFlags.colorTarget != 0; }
            bool isDepthStencilTarget() const { return createInfo.usageFlags.depthStencil != 0; }
            bool isShaderReadable() const { return createInfo.usageFlags.shaderRead != 0; }
            bool isFlippable() const { return createInfo.flags.flippable != 0; }
            bool isShared() const { return createInfo.flags.shared != 0; }
            bool isPrivateScreenPresent() const { return createInfo.flags.privateScreen != 0; }
            bool isTurboSyncSurface() const { return createInfo.flags.turboSync != 0; }
            bool isRestrictedTiledMultiMediaSurface() const { return createInfo.flags.restrictedTiledMultimedia != 0; }

            const ImageMemoryLayout &getMemoryLayout() const { return memoryLayout; }

            const ImageCreateInfo &getCreateInfo() const { return createInfo; }
            uint32_t getNumPlanes() const { return numPlanes; }
            uint32_t getNumSubresources() const { return numSubresources; }
            uint64_t getGpuMemorySize() const { return gpuMemorySize; }
            uint64_t getGpuMemoryAlignment() const { return gpuMemoryAlignment; }
            Buffer *getBoundBuffer() const { return buffer; }

            void determineFormatForPlane(ChannelNumberFormat *format, uint32_t plane) const;

        private:
            ImageCreateInfo createInfo = {};
            uint32_t numPlanes = 1;
            uint32_t numSubresources = 0;
            SubresourceInfo *subresourceInfoList = nullptr;
            uint8_t *tileInfoList = nullptr;
            uint32_t tileInfoStride = 0;

            ImageMemoryLayout memoryLayout = {};

            uint64_t gpuMemorySize = 0;
            uint64_t gpuMemoryAlignment = 0;

            Buffer *buffer = nullptr;
            uint64_t bindOffset = 0;
            bool ownBuffer = false;
        };
    }
}
