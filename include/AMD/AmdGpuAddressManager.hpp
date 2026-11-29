#pragma once

#include "AMD/AmdGpuInfo.hpp"
#include "AMD/AmdGpuImage.hpp"
#include "addrinterface.h"
#include <cstdint>

namespace GPU
{
    namespace Amd
    {
        enum Address2UseVariableSwizzleFlags : uint32_t
        {
            Address2UseVariableSwizzleDefault = 0x0,
            Address2UseVariableSwizzleFull = 0x1,
            Address2UseVariableSwizzleDisable = 0x2,
            Address2UseVariableSwizzleRt1xAa = 0x4,
            Address2UseVariableSwizzleDs1xAa = 0x8,
            Address2UseVariableSwizzleRtMsaa = 0x10,
            Address2UseVariableSwizzleDsMsaa = 0x20,
            Address2UseVariableSwizzleNotRtOrDs = 0x40,
        };

        enum Address2PreferredSwizzleTypeFlags : uint32_t
        {
            Address2PreferredSwizzleZ = 0x1,
            Address2PreferredSwizzleS = 0x2,
            Address2PreferredSwizzleD = 0x4,
            Address2PreferredSwizzleR = 0x8,
            Address2PreferredDefault = 0xF,
        };

        enum Address2Disable4KilobyteSwizzleModeFlags : uint32_t
        {
            Address2Disable4KilobyteSwizzleColor1D = 0x1,
            Address2Disable4KilobyteSwizzleColor2D = 0x2,
            Address2Disable4KilobyteSwizzleColor3D = 0x4,
            Address2Disable4KilobyteSwizzleDepth = 0x8,
        };

        enum NoXorFlags : uint32_t
        {
            NoXorForRenderTarget = 0x1,
            NoXorForTexture = 0x2,
            NoXorOverrideLinear3d = 0x4,
        };

        struct AddressManagerSettings
        {
            uint32_t address2UseVariableSwizzleMode = Address2UseVariableSwizzleDisable;
            uint32_t address2PreferredSwizzleTypeSet = Address2PreferredDefault;
            uint32_t address2Disable256ByteSwizzleMode = 0;
            uint32_t address2Disable4KilobyteSwizzleMode = 0;
            uint32_t noXor = 0;
            bool address2DisableSurfaceModes8BitsPerPixelColor = false;
            bool address2NewSwizzleModeDetermination = false;
            bool workaroundForceLinearHeight16Alignment = false;
        };

        class AddressManager
        {
        public:
            static AddressManager *create(const Info &info);

            virtual ~AddressManager() = default;

            virtual bool init(const Info &info);
            virtual void destroy();

            ADDR_HANDLE getHandle() const
            {
                return addressLibraryHandle;
            }

            uint32_t getGraphicsIpMajor() const
            {
                return graphicsIpMajor;
            }

            void init(uint32_t graphicsIpMajorValue)
            {
                graphicsIpMajor = graphicsIpMajorValue;
            }

            const AddressManagerSettings &getSettings() const
            {
                return settings;
            }

            AddressManagerSettings &getSettings()
            {
                return settings;
            }

            const Info &getInfo() const
            {
                return info;
            }

            bool isGraphics9() const
            {
                return graphicsIpMajor == 9;
            }

            bool isGraphics10() const
            {
                return graphicsIpMajor == 10;
            }

            bool isGraphics11() const
            {
                return graphicsIpMajor == 11;
            }

            bool isGraphics10Plus() const
            {
                return graphicsIpMajor >= 10;
            }

            // Virtual interface overridden by architecture-specific AddressManager classes.
            virtual bool initializeSubresourcesForImage(
                Image *image,
                uint64_t *gpuMemorySize,
                uint64_t *gpuMemoryAlignment,
                ImageMemoryLayout *memoryLayout,
                SubresourceInfo *subresourceInfoList,
                TileInfo *subresourceTileInfoList) const = 0;

            virtual uint32_t getBlockSize(AddrSwizzleMode swizzleMode) const = 0;
            virtual bool isThin(AddrSwizzleMode swizzleMode) const = 0;
            virtual uint32_t getHardwareSwizzleMode(AddrSwizzleMode swizzleMode) const = 0;

            // Number of bytes each subresource occupies in the per-image tile-info list. AddressManager1 and AddressManager2 use
            // different tile-info layouts, so the Image allocates raw storage sized with this stride.
            virtual uint32_t getTileInfoStride() const = 0;

        protected:
            ADDR_HANDLE addressLibraryHandle = nullptr;
            uint32_t graphicsIpMajor = 9;
            Info info = {};
            AddressManagerSettings settings = {};

        private:
            static void *ADDR_API allocateSystemMemory(const ADDR_ALLOCSYSMEM_INPUT *input);
            static ADDR_E_RETURNCODE ADDR_API freeSystemMemory(const ADDR_FREESYSMEM_INPUT *input);
        };
    }
}

#include "AMD/AddressManager1/AmdGpuAddressManager1.hpp"
#include "AMD/AddressManager2/AmdGpuAddressManager2.hpp"