#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <amdgpu.h>
#include <amdgpu_drm.h>

namespace GPU
{
    namespace Amd
    {
        constexpr uint32_t MakeIpVersion(uint32_t major, uint32_t minor, uint32_t stepping) noexcept
        {
            return (major << 16) | (minor << 8) | stepping;
        }

        constexpr uint32_t MakeSdmaIpVersion(uint32_t major, uint32_t minor) noexcept
        {
            return (major << 8) | minor;
        }

        enum class Chip : uint32_t
        {
            Unknown,
            Tahiti, Pitcairn, Verde, Oland, Hainan,
            Bonaire, Kaveri, Kabini, Hawaii,
            Tonga, Iceland, Carrizo, Fiji, Stoney, Polaris10, Polaris11, Polaris12, VegaM,
            Vega10, Vega12, Vega20, Raven, Raven2, Renoir, Mi100, Mi200, Gfx940,
            Navi10, Navi12, Navi14, Gfx1013,
            Navi21, Navi22, VanGogh, Navi23, Navi24, Rembrandt, RaphaelMendocino,
            Navi31, Navi32, Navi33, Phoenix, Phoenix2,
            Strix1, StrixHalo, Krackan1, Gfx1153, Gfx1156,
            Gfx1170, Gfx1200, Gfx1201, Gfx1210
        };

        enum class VcnIpVersion : uint32_t
        {
            Unknown = 0,
            Vcn1_0_0 = MakeIpVersion(1, 0, 0),
            Vcn1_0_1 = MakeIpVersion(1, 0, 1),
            Vcn2_0_0 = MakeIpVersion(2, 0, 0),
            Vcn2_0_2 = MakeIpVersion(2, 0, 2),
            Vcn2_0_3 = MakeIpVersion(2, 0, 3),
            Vcn2_2_0 = MakeIpVersion(2, 2, 0),
            Vcn2_5_0 = MakeIpVersion(2, 5, 0),
            Vcn2_6_0 = MakeIpVersion(2, 6, 0),
            Vcn3_0_0 = MakeIpVersion(3, 0, 0),
            Vcn3_0_2 = MakeIpVersion(3, 0, 2),
            Vcn3_0_16 = MakeIpVersion(3, 0, 16),
            Vcn3_0_33 = MakeIpVersion(3, 0, 33),
            Vcn3_1_1 = MakeIpVersion(3, 1, 1),
            Vcn3_1_2 = MakeIpVersion(3, 1, 2),
            Vcn4_0_0 = MakeIpVersion(4, 0, 0),
            Vcn4_0_2 = MakeIpVersion(4, 0, 2),
            Vcn4_0_3 = MakeIpVersion(4, 0, 3),
            Vcn4_0_4 = MakeIpVersion(4, 0, 4),
            Vcn4_0_5 = MakeIpVersion(4, 0, 5),
            Vcn4_0_6 = MakeIpVersion(4, 0, 6),
            Vcn5_0_0 = MakeIpVersion(5, 0, 0),
            Vcn5_0_1 = MakeIpVersion(5, 0, 1),
            Vcn5_3_0 = MakeIpVersion(5, 3, 0)
        };

        enum class VpeIpVersion : uint32_t
        {
            Unknown = 0,
            Vpe1_0 = MakeIpVersion(1, 0, 0),
            Vpe1_1 = MakeIpVersion(1, 1, 0),
            Vpe2_0 = MakeIpVersion(2, 0, 0),
            Vpe2_2 = MakeIpVersion(2, 2, 0)
        };

        inline constexpr uint32_t VpeHardwareVersion6_1_0 = MakeIpVersion(6, 1, 0);
        inline constexpr uint32_t VpeHardwareVersion6_1_1 = MakeIpVersion(6, 1, 1);
        inline constexpr uint32_t VpeHardwareVersion6_1_2 = MakeIpVersion(6, 1, 2);
        inline constexpr uint32_t VpeHardwareVersion6_1_3 = MakeIpVersion(6, 1, 3);

        enum class SdmaIpVersion : uint32_t
        {
            Unknown = 0,
            V1_0 = MakeSdmaIpVersion(1, 0),
            V2_0 = MakeSdmaIpVersion(2, 0),
            V2_4 = MakeSdmaIpVersion(2, 4),
            V3_0 = MakeSdmaIpVersion(3, 0),
            V3_1 = MakeSdmaIpVersion(3, 1),
            V4_0 = MakeSdmaIpVersion(4, 0),
            V4_1 = MakeSdmaIpVersion(4, 1),
            V4_2 = MakeSdmaIpVersion(4, 2),
            V4_4 = MakeSdmaIpVersion(4, 4),
            V5_0 = MakeSdmaIpVersion(5, 0),
            V5_2 = MakeSdmaIpVersion(5, 2),
            V6_0 = MakeSdmaIpVersion(6, 0),
            V6_1 = MakeSdmaIpVersion(6, 1),
            V7_0 = MakeSdmaIpVersion(7, 0)
        };

        enum class RtIpVersion : uint32_t
        {
            None = 0,
            V1_0 = 1,
            V1_1 = 2,
            V2_0 = 3,
            V3_0 = 4,
            V3_1 = 6
        };

        struct IpLevel
        {
            uint32_t major = 0;
            uint32_t minor = 0;
            uint32_t stepping = 0;
        };

        struct IpIndirectBufferAlignment{
            uint64_t startAlignmentBytes = 0;
            uint64_t sizeAlignmentDwords = 0;
            uint32_t allocationAlignmentBytes = 0;
        };

        struct IpInfo{
            IpLevel level;
            IpIndirectBufferAlignment indirectBufferAlignment;
            uint32_t numQueues = 0;
            uint32_t numInstances = 0;
            uint32_t availableRingCount = 0;
            uint32_t availableRingMask = 0;
            uint32_t ibPadDwordMask = 0;
            bool supported = false;
        };

        inline constexpr uint32_t IpTypeDwPaddingMinusOne[AMDGPU_HW_IP_NUM] = {
            0x7, 0x7, 0xf, 0xf, 0x3f, 0x3f, 0xf, 0x3f, 0xf, 0xf};

        struct Info
        {
            /* GPU identity */
            const char *name;
            uint32_t pciDeviceId;
            uint32_t family;
            uint32_t chipRevision;
            uint32_t externalRevision;
            uint32_t pciRevisionId = 0;
            uint32_t vceHarvestConfig = 0;
            Chip chip = Chip::Unknown;
            VcnIpVersion vcnIpVersion = VcnIpVersion::Unknown;
            VpeIpVersion vpeIpVersion = VpeIpVersion::Unknown;
            SdmaIpVersion sdmaIpVersion = SdmaIpVersion::Unknown;
            RtIpVersion rtIpVersion = RtIpVersion::None;
            uint32_t gbAddrConfig = 0;
            uint32_t numTilePipes = 0;

            /* GFX6-GFX8 AddrLib create-input data (KMD-reported GB_TILE_MODE registers) */
            uint32_t gbTileMode[32]       = {};
            uint32_t gbMacroTileMode[16]  = {};
            uint32_t mcArbRamcfg          = 0;
            uint32_t backendDisableMask   = 0;

            /* Memory */
            uint64_t vramSizeKb;
            uint64_t vramVisibleSizeKb = 0;
            uint64_t maxHeapSizeKb = 0;
            bool allVramVisible = false;
            uint32_t vramBitWidth = 0;
            uint32_t vramType = AMDGPU_VRAM_TYPE_UNKNOWN;
            uint64_t graphicsApertureRemappingTableSizeKb;
            uint64_t highVaOffset = 0;
            uint64_t highVaMax = 0;
            uint64_t virtualAddressMax;
            uint32_t virtualAddressAlignment = 0;
            uint32_t pteFragmentSize = 0;
            uint32_t gartPageSize = 0;
            bool hasDedicatedVram;

            /* Topology & Compute units */
            uint32_t numCu;
            uint32_t numCuPerSh;
            uint32_t maxShaderEngines;
            uint32_t maxShaderArraysPerEngine;
            uint32_t numShaderEngines = 0;
            uint32_t cuMask[32][2] = {};
            uint32_t sqcInstructionCacheSizeBytes = 0;
            uint32_t sqcScalarCacheSizeBytes = 0;
            uint32_t numSqcPerWgp = 0;

            /* Render Backends - critical for GFX10+ */
            uint32_t numRenderBackendPipes;
            uint64_t enabledRenderBackendPipesMask;
            uint32_t numRenderBackends = 0;
            uint32_t memoryFreqMhz = 0;
            uint32_t memoryFreqMhzEffective = 0;
            uint32_t clockCrystalFreq = 0;
            bool hasValidClockCrystalFrequency = false;
            uint32_t numRenderBackendPipesEnabled = 0;
            uint32_t maxGoodCuPerSa = 0;
            uint32_t maxSe = 0;
            uint32_t maxSaPerSe = 0;
            uint32_t enabledSeMask = 0;
            uint32_t parameterCacheLines = 0;
            uint32_t primitiveBufferBatchMaxAllocationCount = 0;
            bool hasVirtualMemory = false;
            bool hasUserptr = false;
            bool hasSyncobj = false;
            bool hasFenceToHandle = false;
            bool hasEqaaSurfaceAllocator = false;
            bool cpdmaPrefetchWritesMemory = false;
            bool cpDmaSupportsSparse = false;
            bool hasSparse = false;
            bool hasSparseImage3d = false;
            bool hasSparseImageStandard3d = false;
            bool hasSparseUnalignedMipSize = false;
            bool hasGpuvmFaultQuery = false;
            bool hasTmzSupport = false;
            bool hasTrapHandlerSupport = false;
            bool hasClearState = false;
            bool hasDistributedTessellation = false;
            bool hasDccConstantEncode = false;
            bool hasTcCompatibleHtile = false;
            bool hasEtcSupport = false;
            bool hasRbPlus = false;
            bool rbPlusAllowed = false;
            bool hasOutOfOrderRasterization = false;
            bool hasLoadContextRegisterPacket = false;
            bool has32BitPredication = false;
            bool sdmaSupportsSparse = false;
            bool sdmaSupportsCompression = false;
            bool canChainIb2 = false;
            bool hasCpDma = false;
            bool gfx12SupportsDisplayDcc = false;
            bool gfx12SupportsDccWriteCompressDisable = false;
            bool hasDefaultZeroVramSupport = false;
            bool hasImageOpcodes = false;
            bool hasKernelQueueRegisterShadowing = false;
            bool hasSetContextPairs = false;
            bool hasSetShaderPairs = false;
            bool hasSetUconfigPairs = false;
            bool hasSetContextPairsPacked = false;
            bool hasSetShaderPairsPacked = false;
            bool isVirtio = false;
            bool tccRbNonCoherent = false;
            bool cpSdmaGeUseSystemMemoryScope = false;
            bool cpDmaUseL2 = false;
            bool gfxIbPadWithType2 = false;
            bool useDisplayDccWithRetileBlit = false;
            bool useDisplayDccUnaligned = false;

            /* Math for Preamble/Dispatch */
            uint32_t minGoodCuPerSa;
            uint32_t lateAllocWave64;
            uint32_t cuMaskVs;

            /* Clocks */
            uint32_t maxGpuFreqMhz;

            /* Firmware versions */
            uint32_t microengineFirmwareVersion;
            uint32_t microengineComputeFirmwareVersion;
            uint32_t prefetchParserFirmwareVersion;
            uint32_t microengineFirmwareFeature = 0;

            /* GFX10/11+ specifics */
            uint32_t primitiveAssemblyScanConverterTileSteeringOverride;
            uint32_t gl2CacheSizeKb;
            uint32_t mallSizeMb; // Infinity Cache
            uint64_t tcpCacheSizeBytes = 0;
            uint64_t l1CacheSizeBytes = 0;
            uint64_t l2CacheSizeBytes = 0;
            uint32_t l3CacheSizeMb = 0;
            uint32_t maxTccBlocks = 0;
            uint32_t numTccBlocks = 0;
            uint32_t tccCacheLineSize = 0;
            bool hasL2Uncached = false;
            bool hasOutOfOrderUncachedL2 = false;

            /* DRM version */
            uint32_t drmMajorVersion;
            uint32_t drmMinorVersion;

            bool query(int fd, amdgpu_device_handle dev);
            void print() const;

            IpInfo ipInfo[AMDGPU_HW_IP_NUM] = {};
            uint32_t userqIpMask = 0;
            bool hasGraphics = false;

            IpInfo &graphicsIpInfo() { return ipInfo[AMDGPU_HW_IP_GFX]; }
            const IpInfo &graphicsIpInfo() const { return ipInfo[AMDGPU_HW_IP_GFX]; }
            IpInfo &computeIpInfo() { return ipInfo[AMDGPU_HW_IP_COMPUTE]; }
            const IpInfo &computeIpInfo() const { return ipInfo[AMDGPU_HW_IP_COMPUTE]; }
            IpInfo &sdmaIpInfo() { return ipInfo[AMDGPU_HW_IP_DMA]; }
            const IpInfo &sdmaIpInfo() const { return ipInfo[AMDGPU_HW_IP_DMA]; }

            bool isIntegrated() const;

            /* ASIC identification (mirrors the Pal Is<Asic> device helpers) */
            bool isVega10() const;
            bool isVega12() const;
            bool isVega20() const;
            bool isRaven() const;
            bool isRaven2() const;
            bool isRenoir() const;
            bool isNavi() const;

            /* True for GFX9 parts with Render Backend Plus (Vega family) */
            bool hasRenderBackendPlus() const { return isVega10() || isVega12() || isVega20(); }

        private:
            bool queryGpuInfo(amdgpu_device_handle dev);
            bool queryDeviceInfo(amdgpu_device_handle dev, drm_amdgpu_info_device &devinfo);
            bool queryMemoryInfo(amdgpu_device_handle dev, const drm_amdgpu_info_device &devinfo);
            bool queryQueueInfo(amdgpu_device_handle dev, const drm_amdgpu_info_device &devinfo);
            bool queryFirmwareVersions(amdgpu_device_handle dev);
            bool fillHardwareIpInfo(uint32_t ipType, const drm_amdgpu_info_device &devinfo,
                                    const drm_amdgpu_info_hw_ip &ipInfo);
            bool identifyChip(const drm_amdgpu_info_device &devinfo);
            void identifyIpVersions();
            void identifyVcnIpVersion();
            void identifyVpeIpVersion();
            void identifySdmaIpVersion();
            void identifyRayTracingIpVersion();
            void fillFeatureInfo(const drm_amdgpu_info_device &devinfo);
            void fillTilingInfo();
            void fillMemoryInfo(const drm_amdgpu_info_device &devinfo,
                                const drm_amdgpu_memory_info &meminfo);
            void fillCacheInfo(const drm_amdgpu_info_device &devinfo);
            void fillHardwareInfo(const drm_amdgpu_info_device &devinfo);
            void fillCuMasks(const drm_amdgpu_info_device &devinfo, uint32_t gfxMajor);
            void identifyEnabledShaderEngines(uint32_t gfxMajor, uint32_t gfxMinor);
            void calculateCuDistribution(uint32_t gfxMajor);
            void setGraphicsIbPadding();
            void setDisplayDccOptions();
            void fillParameterCacheInfo();
        };
    }
}
