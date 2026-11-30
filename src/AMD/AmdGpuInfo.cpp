#include "AMD/AmdGpuInfo.hpp"
#include "AMD/AmdGpuAsic.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>

namespace GPU::Amd
{
    static constexpr uint32_t NumPipesMask = 0x7;
    static constexpr uint32_t LegacyPipeConfigShift = 8;
    static constexpr uint32_t LegacyPipeConfigMask = 0x1f;
    static constexpr uint32_t Color2dTileModeIndex = 14;

    static inline constexpr uint32_t getPipeCountLog2(uint32_t gbAddrConfig)
    {
        return gbAddrConfig & NumPipesMask;
    }

    static inline constexpr uint32_t getTilePipeCount(uint32_t gbAddrConfig)
    {
        return 1u << getPipeCountLog2(gbAddrConfig);
    }

    static inline constexpr uint32_t getLegacyPipeConfig(uint32_t color2dTileMode)
    {
        return (color2dTileMode >> LegacyPipeConfigShift) & LegacyPipeConfigMask;
    }

    static uint64_t roundUp(uint64_t value, uint64_t alignment)
    {
        return ((value + alignment - 1) / alignment) * alignment;
    }

    static uint64_t fixVramSize(uint64_t size)
    {
        return roundUp(size, 256ull * 1024 * 1024);
    }

    static uint64_t roundUpToKb(uint64_t sizeBytes)
    {
        return (sizeBytes + 1023) / 1024;
    }

    static uint32_t bitCount(uint64_t value)
    {
        return __builtin_popcountll(value);
    }

    static bool isGfxAtLeast(uint32_t major, uint32_t minor, uint32_t targetMajor, uint32_t targetMinor)
    {
        return major > targetMajor || (major == targetMajor && minor >= targetMinor);
    }

    static uint32_t numPipesFromLegacyPipeConfig(uint32_t pipeConfig)
    {
        if (pipeConfig == 0)
            return 2;
        if (pipeConfig >= 4 && pipeConfig <= 7)
            return 4;
        if (pipeConfig >= 8 && pipeConfig <= 14)
            return 8;
        if (pipeConfig == 16 || pipeConfig == 17)
            return 16;

        assert(false && "Invalid legacy pipe configuration");
        return 0;
    }

    static uint32_t memoryOpsPerClock(uint32_t type)
    {
        switch (type)
        {
        case AMDGPU_VRAM_TYPE_GDDR5:
            return 4;
        case AMDGPU_VRAM_TYPE_GDDR1:
        case AMDGPU_VRAM_TYPE_DDR2:
        case AMDGPU_VRAM_TYPE_GDDR3:
        case AMDGPU_VRAM_TYPE_GDDR4:
        case AMDGPU_VRAM_TYPE_HBM:
        case AMDGPU_VRAM_TYPE_DDR3:
        case AMDGPU_VRAM_TYPE_DDR4:
        case AMDGPU_VRAM_TYPE_GDDR6:
        case AMDGPU_VRAM_TYPE_DDR5:
        case AMDGPU_VRAM_TYPE_LPDDR4:
        case AMDGPU_VRAM_TYPE_LPDDR5:
            return 2;
        default:
            return 1;
        }
    }

    static bool isSupportedGfxVersion(uint32_t gfxMajor, uint32_t gfxMinor, uint32_t computeMajor)
    {
        const bool knownVersion =
            (gfxMajor == 12 && (gfxMinor == 0 || gfxMinor == 1)) ||
            (gfxMajor == 11 && (gfxMinor == 0 || gfxMinor == 5 || gfxMinor == 7)) ||
            (gfxMajor == 10 && (gfxMinor == 1 || gfxMinor == 3)) ||
            gfxMajor == 9 || computeMajor == 9 || gfxMajor == 8 || gfxMajor == 7 || gfxMajor == 6;

        if (!knownVersion)
            fprintf(stderr, "amdgpu: Unknown gfx version: %u.%u\n", gfxMajor, gfxMinor);

        return knownVersion;
    }

    bool Info::isIntegrated() const
    {
        return !hasDedicatedVram;
    }

    bool Info::isVega10() const
    {
        return chip == Chip::Vega10;
    }

    bool Info::isVega12() const
    {
        return chip == Chip::Vega12;
    }

    bool Info::isVega20() const
    {
        return chip == Chip::Vega20;
    }

    bool Info::isRaven() const
    {
        return chip == Chip::Raven;
    }

    bool Info::isRaven2() const
    {
        return chip == Chip::Raven2;
    }

    bool Info::isRenoir() const
    {
        return chip == Chip::Renoir;
    }

    bool Info::isNavi() const
    {
        return chip == Chip::Navi10 || chip == Chip::Navi12 || chip == Chip::Navi14 ||
               chip == Chip::Gfx1013 || chip == Chip::Navi21 || chip == Chip::Navi22 ||
               chip == Chip::Navi23 || chip == Chip::Navi24 || chip == Chip::Navi31 ||
               chip == Chip::Navi32 || chip == Chip::Navi33;
    }

    bool Info::query(int fd, amdgpu_device_handle dev)
    {
        (void)fd;
        drm_amdgpu_info_device devinfo = {};

        if (!queryGpuInfo(dev))
            return false;
        if (!queryDeviceInfo(dev, devinfo))
            return false;
        if (!queryQueueInfo(dev, devinfo))
            return false;
        if (!identifyChip(devinfo))
            return false;

        const IpLevel &gfxIpVersion = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        if (!isSupportedGfxVersion(gfxIpVersion.major, gfxIpVersion.minor, computeIpInfo().level.major))
            return false;
        identifyIpVersions();
        if (!queryMemoryInfo(dev, devinfo))
            return false;
        if (!queryFirmwareVersions(dev))
            return false;

        fillHardwareInfo(devinfo);
        fillTilingInfo();
        fillFeatureInfo(devinfo);
        return true;
    }

    bool Info::queryGpuInfo(amdgpu_device_handle dev)
    {
        struct amdgpu_gpu_info amdinfo = {};
        if (amdgpu_query_gpu_info(dev, &amdinfo) < 0)
        {
            fprintf(stderr, "amd_gpu_info: failed to query gpu info\n");
            return false;
        }

        name = amdgpu_get_marketing_name(dev);
        gbAddrConfig = amdinfo.gb_addr_cfg;
        vramBitWidth = amdinfo.vram_bit_width;

        // GFX6-GFX8 AddrLib needs the GB_TILE_MODE/GB_MACROTILE_MODE register values and MC_ARB_RAMCFG.
        memcpy(gbTileMode, amdinfo.gb_tile_mode, sizeof(gbTileMode));
        memcpy(gbMacroTileMode, amdinfo.gb_macro_tile_mode, sizeof(gbMacroTileMode));
        mcArbRamcfg = amdinfo.mc_arb_ramcfg;
        backendDisableMask = amdinfo.backend_disable[0];
        return true;
    }

    bool Info::queryDeviceInfo(amdgpu_device_handle dev, drm_amdgpu_info_device &devinfo)
    {
        if (amdgpu_query_info(dev, AMDGPU_INFO_DEV_INFO, sizeof(devinfo), &devinfo))
        {
            fprintf(stderr, "amd_gpu_info: failed to query device info\n");
            return false;
        }

        if (devinfo.num_shader_engines == 0 || devinfo.num_shader_arrays_per_engine == 0)
        {
            fprintf(stderr, "amd_gpu_info: kernel reported 0 shader arrays\n");
            return false;
        }

        pciDeviceId = devinfo.device_id;
        family = devinfo.family;
        chipRevision = devinfo.chip_rev;
        externalRevision = devinfo.external_rev;
        pciRevisionId = devinfo.pci_rev;
        vceHarvestConfig = devinfo.vce_harvest_config;
        userqIpMask = devinfo.userq_ip_mask;
        hasDedicatedVram = !(devinfo.ids_flags & AMDGPU_IDS_FLAGS_FUSION);
        maxShaderEngines = devinfo.num_shader_engines;
        maxShaderArraysPerEngine = devinfo.num_shader_arrays_per_engine;
        maxGpuFreqMhz = devinfo.max_engine_clock / 1000;
        memoryFreqMhz = devinfo.max_memory_clock / 1000;
        memoryFreqMhzEffective = memoryFreqMhz;
        numCuPerSh = devinfo.num_cu_per_sh;
        numRenderBackendPipes = devinfo.num_rb_pipes;
        enabledRenderBackendPipesMask = devinfo.enabled_rb_pipes_mask |
                                        ((uint64_t)devinfo.enabled_rb_pipes_mask_hi << 32);
        primitiveAssemblyScanConverterTileSteeringOverride = devinfo.pa_sc_tile_steering_override;
        gl2CacheSizeKb = devinfo.gl2c_cache_size; // only set on graphics11+
        virtualAddressMax = devinfo.virtual_address_max;
        return true;
    }

    bool Info::queryMemoryInfo(amdgpu_device_handle dev, const drm_amdgpu_info_device &devinfo)
    {
        struct drm_amdgpu_memory_info meminfo = {};
        if (amdgpu_query_info(dev, AMDGPU_INFO_MEMORY, sizeof(meminfo), &meminfo))
        {
            fprintf(stderr, "amd_gpu_info: failed to query memory info\n");
            return false;
        }

        fillMemoryInfo(devinfo, meminfo);
        return true;
    }

    void Info::fillMemoryInfo(const drm_amdgpu_info_device &devinfo,
                              const drm_amdgpu_memory_info &meminfo)
    {
        vramSizeKb = roundUpToKb(fixVramSize(meminfo.vram.total_heap_size));
        vramVisibleSizeKb = roundUpToKb(meminfo.cpu_accessible_vram.total_heap_size);
        graphicsApertureRemappingTableSizeKb = roundUpToKb(meminfo.gtt.total_heap_size);
        allVramVisible = static_cast<double>(vramSizeKb) * 0.9 < vramVisibleSizeKb;

        highVaOffset = devinfo.high_va_offset;
        highVaMax = devinfo.high_va_max;
        virtualAddressMax = devinfo.virtual_address_max;
        virtualAddressAlignment = devinfo.virtual_address_alignment;
        pteFragmentSize = devinfo.pte_fragment_size;
        gartPageSize = devinfo.gart_page_size;
        hasDedicatedVram = !(devinfo.ids_flags & AMDGPU_IDS_FLAGS_FUSION);
        maxHeapSizeKb = hasDedicatedVram ? vramSizeKb : graphicsApertureRemappingTableSizeKb;

        vramType = devinfo.vram_type;
        vramBitWidth = devinfo.vram_bit_width;
        gl2CacheSizeKb = devinfo.gl2c_cache_size;
        maxTccBlocks = devinfo.num_tcc_blocks;
        const uint32_t disabledTccBlocks = bitCount(devinfo.tcc_disabled_mask);
        numTccBlocks = disabledTccBlocks < maxTccBlocks ? maxTccBlocks - disabledTccBlocks : 0;

        fillCacheInfo(devinfo);
    }

    void Info::fillCacheInfo(const drm_amdgpu_info_device &devinfo)
    {
        const IpLevel &gfxIpVersion = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        const uint32_t gfxMajor = gfxIpVersion.major;
        const uint32_t gfxMinor = gfxIpVersion.minor;
        hasL2Uncached = gfxMajor >= 9;
        hasOutOfOrderUncachedL2 = gfxMajor == 12;

        if (gfxMajor >= 10)
            tccCacheLineSize = gfxMajor >= 12 ? 256 : 128;
        else
            tccCacheLineSize = (!hasGraphics && IsFamilyAi(family) &&
                                (IsMi200(externalRevision) || IsGfx940(externalRevision)))
                                   ? 128
                                   : 64;

        const bool isNavi33 = family == FamilyNv3 && IsNavi33(externalRevision);
        if (gfxMajor >= 11 && !isNavi33)
        {
            tcpCacheSizeBytes = static_cast<uint64_t>(devinfo.tcp_cache_size) * 1024;
            l1CacheSizeBytes = static_cast<uint64_t>(devinfo.gl1c_cache_size) * 1024;
            l2CacheSizeBytes = static_cast<uint64_t>(devinfo.gl2c_cache_size) * 1024;
            l3CacheSizeMb = static_cast<uint32_t>((devinfo.mall_size + (1024 * 1024 - 1)) / (1024 * 1024));
            mallSizeMb = l3CacheSizeMb;
            return;
        }

        if (gfxMajor >= 11)
        {
            tcpCacheSizeBytes = 32 * 1024;
            l1CacheSizeBytes = 256 * 1024;
        }
        else
        {
            tcpCacheSizeBytes = 16 * 1024;
            l1CacheSizeBytes = 128 * 1024;
        }

        if (isGfxAtLeast(gfxMajor, gfxMinor, 10, 3) && hasDedicatedVram)
        {
            const bool isNavi21Or22 = family == FamilyNv &&
                                      (IsNavi21(externalRevision) || IsNavi22(externalRevision));
            l3CacheSizeMb = numTccBlocks * (isNavi21Or22 ? 8 : 4);
            mallSizeMb = l3CacheSizeMb;
        }

        const bool l2Size64KbPerTcc =
            (IsFamilySi(family) && (IsTahiti(externalRevision) || IsPitcairn(externalRevision) ||
                                    IsOland(externalRevision))) ||
            (IsFamilyCi(family) && IsHawaii(externalRevision)) ||
            (IsFamilyKv(family) && (IsKalindi(externalRevision) || IsGodavari(externalRevision))) ||
            (IsFamilyVi(family) && IsTonga(externalRevision)) ||
            (IsFamilyCz(family) && IsStoney(externalRevision)) ||
            (IsFamilyRv(family) && IsRaven2(externalRevision));
        const bool l2Size128KbPerTcc =
            (IsFamilySi(family) && (IsCapeverde(externalRevision) || IsHainan(externalRevision))) ||
            (IsFamilyCi(family) && IsBonaire(externalRevision)) ||
            (IsFamilyKv(family) && (IsSpectre(externalRevision) || IsSpooky(externalRevision))) ||
            (IsFamilyVi(family) && (IsIceland(externalRevision) || IsFiji(externalRevision) ||
                                    IsPolaris12(externalRevision) || IsVegaM(externalRevision))) ||
            (IsFamilyCz(family) && (IsCarrizo(externalRevision) || IsBristol(externalRevision))) ||
            IsFamilyRpl(family) || IsFamilyMdn(family);

        if (IsFamilyRmb(family) || IsFamilyPhx(family))
            l2CacheSizeBytes = static_cast<uint64_t>(numTccBlocks) * 512 * 1024;
        else if (l2Size64KbPerTcc)
            l2CacheSizeBytes = static_cast<uint64_t>(numTccBlocks) * 64 * 1024;
        else if (l2Size128KbPerTcc)
            l2CacheSizeBytes = static_cast<uint64_t>(numTccBlocks) * 128 * 1024;
        else
            l2CacheSizeBytes = static_cast<uint64_t>(numTccBlocks) * 256 * 1024;
    }

    bool Info::queryQueueInfo(amdgpu_device_handle dev, const drm_amdgpu_info_device &devinfo)
    {
        for (uint32_t ipType = 0; ipType < AMDGPU_HW_IP_NUM; ++ipType)
        {
            drm_amdgpu_info_hw_ip kernelIpInfo = {};
            if (amdgpu_query_hw_ip_info(dev, ipType, 0, &kernelIpInfo) < 0)
                continue;

            if (fillHardwareIpInfo(ipType, devinfo, kernelIpInfo))
            {
                uint32_t instanceCount = 0;
                if (amdgpu_query_hw_ip_count(dev, ipType, &instanceCount) == 0)
                    ipInfo[ipType].numInstances = instanceCount;
            }
        }

        return graphicsIpInfo().supported || computeIpInfo().supported;
    }

    bool Info::fillHardwareIpInfo(uint32_t ipType, const drm_amdgpu_info_device &devinfo,
                                  const drm_amdgpu_info_hw_ip &kernelIpInfo)
    {
        if (ipType >= AMDGPU_HW_IP_NUM)
            return false;

        IpInfo &ip = ipInfo[ipType];
        const bool hasUserQueue = (userqIpMask & (1u << ipType)) != 0;

        if (hasUserQueue)
        {
            ip.numQueues = 1;
        }
        else if (kernelIpInfo.available_rings)
        {
            if (ipType == AMDGPU_HW_IP_COMPUTE && devinfo.family == FamilyNv &&
                IsGfx1013(devinfo.external_rev))
                return false;

            ip.numQueues = __builtin_popcount(kernelIpInfo.available_rings);
        }
        else
        {
            return false;
        }

        ip.supported = true;
        ip.availableRingCount = __builtin_popcount(kernelIpInfo.available_rings);
        ip.availableRingMask = kernelIpInfo.available_rings;

        if (kernelIpInfo.ip_discovery_version)
        {
            ip.level.major = (kernelIpInfo.ip_discovery_version >> 16) & 0xff;
            ip.level.minor = (kernelIpInfo.ip_discovery_version >> 8) & 0xff;
            ip.level.stepping = kernelIpInfo.ip_discovery_version & 0xff;
        }
        else
        {
            ip.level.major = kernelIpInfo.hw_ip_version_major;
            ip.level.minor = kernelIpInfo.hw_ip_version_minor;

            if (devinfo.family == FamilyNv &&
                (IsNavi10(devinfo.external_rev) || IsNavi12(devinfo.external_rev) ||
                 IsNavi14(devinfo.external_rev)))
            {
                ipInfo[AMDGPU_HW_IP_GFX].level.minor = 1;
                ipInfo[AMDGPU_HW_IP_COMPUTE].level.minor = 1;
            }
            else if (devinfo.family == FamilyNv || IsFamilyVgh(devinfo.family) ||
                     IsFamilyRmb(devinfo.family) || IsFamilyRpl(devinfo.family) ||
                     IsFamilyMdn(devinfo.family))
            {
                ipInfo[AMDGPU_HW_IP_GFX].level.minor = 3;
                ipInfo[AMDGPU_HW_IP_COMPUTE].level.minor = 3;
            }
        }

        ip.indirectBufferAlignment.startAlignmentBytes = kernelIpInfo.ib_start_alignment;
        ip.indirectBufferAlignment.sizeAlignmentDwords = kernelIpInfo.ib_size_alignment;
        ip.indirectBufferAlignment.allocationAlignmentBytes =
            std::max(std::max(kernelIpInfo.ib_start_alignment, kernelIpInfo.ib_size_alignment), 256u);
        ip.ibPadDwordMask = IpTypeDwPaddingMinusOne[ipType];

        if (ipType == AMDGPU_HW_IP_GFX && ip.numQueues > 0)
            hasGraphics = true;

        return true;
    }

    bool Info::identifyChip(const drm_amdgpu_info_device &devinfo)
    {
        chip = Chip::Unknown;
        const uint32_t revision = devinfo.external_rev;
        const auto isRevision = [revision](AsicRevisionRange range)
        {
            return IsAsicRevision(revision, range);
        };

        switch (devinfo.family)
        {
        case FamilySi:
            if (isRevision(AsicRevision::Tahiti))
                chip = Chip::Tahiti;
            else if (isRevision(AsicRevision::Pitcairn))
                chip = Chip::Pitcairn;
            else if (isRevision(AsicRevision::Capeverde))
                chip = Chip::Verde;
            else if (isRevision(AsicRevision::Oland))
                chip = Chip::Oland;
            else if (isRevision(AsicRevision::Hainan))
                chip = Chip::Hainan;
            break;
        case FamilyCi:
            if (isRevision(AsicRevision::Bonaire))
                chip = Chip::Bonaire;
            else if (isRevision(AsicRevision::Hawaii))
                chip = Chip::Hawaii;
            break;
        case FamilyKv:
            if (isRevision(AsicRevision::Spectre) || isRevision(AsicRevision::Spooky))
                chip = Chip::Kaveri;
            else if (isRevision(AsicRevision::Kalindi) || isRevision(AsicRevision::Godavari))
                chip = Chip::Kabini;
            break;
        case FamilyVi:
            if (isRevision(AsicRevision::Iceland))
                chip = Chip::Iceland;
            else if (isRevision(AsicRevision::Tonga))
                chip = Chip::Tonga;
            else if (isRevision(AsicRevision::Fiji))
                chip = Chip::Fiji;
            else if (isRevision(AsicRevision::Polaris10))
                chip = Chip::Polaris10;
            else if (isRevision(AsicRevision::Polaris11))
                chip = Chip::Polaris11;
            else if (isRevision(AsicRevision::Polaris12))
                chip = Chip::Polaris12;
            else if (isRevision(AsicRevision::VegaM))
                chip = Chip::VegaM;
            break;
        case FamilyCz:
            if (isRevision(AsicRevision::Carrizo))
                chip = Chip::Carrizo;
            else if (isRevision(AsicRevision::Stoney))
                chip = Chip::Stoney;
            break;
        case FamilyAi:
            if (isRevision(AsicRevision::Vega10))
                chip = Chip::Vega10;
            else if (isRevision(AsicRevision::Vega12))
                chip = Chip::Vega12;
            else if (isRevision(AsicRevision::Vega20))
                chip = Chip::Vega20;
            else if (isRevision(AsicRevision::Mi100))
                chip = Chip::Mi100;
            else if (isRevision(AsicRevision::Mi200))
                chip = Chip::Mi200;
            else if (isRevision(AsicRevision::Gfx940))
                chip = Chip::Gfx940;
            break;
        case FamilyRv:
            if (isRevision(AsicRevision::Raven))
                chip = Chip::Raven;
            else if (isRevision(AsicRevision::Raven2))
                chip = Chip::Raven2;
            else if (isRevision(AsicRevision::Renoir))
                chip = Chip::Renoir;
            break;
        case FamilyNv:
            if (isRevision(AsicRevision::Navi10))
                chip = Chip::Navi10;
            else if (isRevision(AsicRevision::Navi12))
                chip = Chip::Navi12;
            else if (isRevision(AsicRevision::Navi14))
                chip = Chip::Navi14;
            else if (isRevision(AsicRevision::Gfx1013))
                chip = Chip::Gfx1013;
            else if (isRevision(AsicRevision::Navi21))
                chip = Chip::Navi21;
            else if (isRevision(AsicRevision::Navi22))
                chip = Chip::Navi22;
            else if (isRevision(AsicRevision::Navi23))
                chip = Chip::Navi23;
            else if (isRevision(AsicRevision::Navi24))
                chip = Chip::Navi24;
            break;
        case FamilyVgh:
            if (isRevision(AsicRevision::VanGogh))
                chip = Chip::VanGogh;
            break;
        case FamilyRmb:
            if (isRevision(AsicRevision::Rembrandt))
                chip = Chip::Rembrandt;
            break;
        case FamilyRpl:
            if (isRevision(AsicRevision::Raphael))
                chip = Chip::RaphaelMendocino;
            break;
        case FamilyMdn:
            if (isRevision(AsicRevision::Mendocino))
                chip = Chip::RaphaelMendocino;
            break;
        case FamilyNv3:
            if (isRevision(AsicRevision::Navi31))
                chip = Chip::Navi31;
            else if (isRevision(AsicRevision::Navi32))
                chip = Chip::Navi32;
            else if (isRevision(AsicRevision::Navi33))
                chip = Chip::Navi33;
            break;
        case FamilyPhx:
            if (isRevision(AsicRevision::Phoenix1) || isRevision(AsicRevision::HawkPoint1))
                chip = Chip::Phoenix;
            else if (isRevision(AsicRevision::Phoenix2) || isRevision(AsicRevision::HawkPoint2))
                chip = Chip::Phoenix2;
            break;
        case FamilyStx:
            if (isRevision(AsicRevision::Strix1))
                chip = Chip::Strix1;
            else if (isRevision(AsicRevision::StrixHalo))
                chip = Chip::StrixHalo;
            else if (isRevision(AsicRevision::Krackan1))
                chip = Chip::Krackan1;
            else if (isRevision(AsicRevision::Gfx1153))
                chip = Chip::Gfx1153;
            else if (isRevision(AsicRevision::Gfx1156))
                chip = Chip::Gfx1156;
            break;
        case FamilyGfx1170:
            if (isRevision(AsicRevision::Gfx1170))
                chip = Chip::Gfx1170;
            break;
        case FamilyNv4:
            if (graphicsIpInfo().level.minor == 0)
            {
                if (isRevision(AsicRevision::Gfx1200))
                    chip = Chip::Gfx1200;
                else if (isRevision(AsicRevision::Gfx1201))
                    chip = Chip::Gfx1201;
            }
            else if (graphicsIpInfo().level.minor == 1)
            {
                chip = Chip::Gfx1210;
            }
            break;
        default:
            break;
        }

        if (chip == Chip::Unknown)
        {
            fprintf(stderr, "amdgpu: unknown (family_id, chip_external_rev): (%u, %u)\n",
                    devinfo.family, devinfo.external_rev);
            return false;
        }

        return true;
    }

    void Info::identifyIpVersions()
    {
        identifyVcnIpVersion();
        identifyVpeIpVersion();
        identifySdmaIpVersion();
        identifyRayTracingIpVersion();
    }

    void Info::identifyVcnIpVersion()
    {
        vcnIpVersion = VcnIpVersion::Unknown;
        for (uint32_t ipType = AMDGPU_HW_IP_VCN_DEC; ipType <= AMDGPU_HW_IP_VCN_JPEG; ++ipType)
        {
            IpInfo &ip = ipInfo[ipType];
            if (!ip.numQueues)
                continue;

            uint32_t version = MakeIpVersion(ip.level.major, ip.level.minor, ip.level.stepping);
            if (chip == Chip::Navi24 && version == static_cast<uint32_t>(VcnIpVersion::Vcn3_0_0))
                version = static_cast<uint32_t>(VcnIpVersion::Vcn3_0_33);

            vcnIpVersion = static_cast<VcnIpVersion>(version);
            break;
        }
    }

    void Info::identifyVpeIpVersion()
    {
        const IpLevel &vpe = ipInfo[AMDGPU_HW_IP_VPE].level;
        const uint32_t reportedVpeVersion = MakeIpVersion(vpe.major, vpe.minor, vpe.stepping);
        uint32_t vpeVersion = reportedVpeVersion;
        if (reportedVpeVersion == VpeHardwareVersion6_1_0 ||
            reportedVpeVersion == VpeHardwareVersion6_1_3)
        {
            vpeVersion = static_cast<uint32_t>(VpeIpVersion::Vpe1_0);
        }
        else if (reportedVpeVersion == VpeHardwareVersion6_1_1 ||
                 reportedVpeVersion == VpeHardwareVersion6_1_2)
        {
            vpeVersion = static_cast<uint32_t>(VpeIpVersion::Vpe1_1);
        }

        vpeIpVersion = static_cast<VpeIpVersion>(vpeVersion);
    }

    void Info::identifySdmaIpVersion()
    {
        const IpLevel &sdma = sdmaIpInfo().level;
        sdmaIpVersion = static_cast<SdmaIpVersion>(MakeSdmaIpVersion(sdma.major, sdma.minor));
    }

    void Info::identifyRayTracingIpVersion()
    {
        const IpLevel &gfxIpVersion = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        if (gfxIpVersion.major >= 12)
            rtIpVersion = RtIpVersion::V3_1;
        else if (gfxIpVersion.major >= 11)
            rtIpVersion = RtIpVersion::V2_0;
        else if (isGfxAtLeast(gfxIpVersion.major, gfxIpVersion.minor, 10, 3) ||
                 chip == Chip::Gfx1013)
            rtIpVersion = RtIpVersion::V1_1;
        else
            rtIpVersion = RtIpVersion::None;
    }

    bool Info::queryFirmwareVersions(amdgpu_device_handle dev)
    {
        uint32_t meFeature = 0, mecFeature = 0, pfpFeature = 0;

        if (amdgpu_query_firmware_version(dev, AMDGPU_INFO_FW_GFX_ME, 0, 0, &microengineFirmwareVersion, &meFeature) < 0)
        {
            return false;
        }
        microengineFirmwareFeature = meFeature;
        if (amdgpu_query_firmware_version(dev, AMDGPU_INFO_FW_GFX_MEC, 0, 0, &microengineComputeFirmwareVersion, &mecFeature) < 0)
        {
            return false;
        }
        if (amdgpu_query_firmware_version(dev, AMDGPU_INFO_FW_GFX_PFP, 0, 0, &prefetchParserFirmwareVersion, &pfpFeature) < 0)
        {
            return false;
        }
        return true;
    }

    void Info::fillHardwareInfo(const drm_amdgpu_info_device &devinfo)
    {
        const IpLevel &gfx = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        const uint32_t gfxMajor = gfx.major;

        memoryFreqMhzEffective *= memoryOpsPerClock(vramType);
        maxSe = maxShaderEngines;
        maxSaPerSe = maxShaderArraysPerEngine;
        numRenderBackends = numRenderBackendPipes;
        if (chip == Chip::Kaveri)
            numRenderBackends = 2;

        clockCrystalFreq = devinfo.gpu_counter_freq;
        hasValidClockCrystalFrequency = clockCrystalFreq != 0;
        if (!clockCrystalFreq)
        {
            fprintf(stderr, "amdgpu: clock crystal frequency is 0, timestamps will be wrong\n");
            clockCrystalFreq = 1;
        }

        cpSdmaGeUseSystemMemoryScope = gfxMajor >= 12;
        cpDmaUseL2 = gfxMajor >= 7 && !cpSdmaGeUseSystemMemoryScope;
        sqcInstructionCacheSizeBytes = devinfo.sqc_inst_cache_size * 1024;
        sqcScalarCacheSizeBytes = devinfo.sqc_data_cache_size * 1024;
        numSqcPerWgp = devinfo.num_sqc_per_wgp;

        fillCuMasks(devinfo, gfxMajor);
        identifyEnabledShaderEngines(gfxMajor, gfx.minor);
        calculateCuDistribution(gfxMajor);
        setGraphicsIbPadding();
        setDisplayDccOptions();
        fillParameterCacheInfo();
    }

    void Info::fillCuMasks(const drm_amdgpu_info_device &devinfo, uint32_t gfxMajor)
    {
        numCu = 0;
        for (uint32_t se = 0; se < maxShaderEngines; ++se)
        {
            for (uint32_t sa = 0; sa < maxShaderArraysPerEngine; ++sa)
            {
                if (gfxMajor >= 11)
                {
                    // The GFX11+ mapping uses two bitmap columns for each group of four engines.
                    assert(maxShaderEngines <= 8);
                    assert(maxShaderArraysPerEngine <= 2);
                    cuMask[se][sa] = devinfo.cu_bitmap[se % 4][(se / 4) * 2 + sa];
                }
                else if (chip == Chip::Mi100)
                {
                    // MI100 maps up to sixteen engines into the four-by-four kernel bitmap.
                    assert(maxShaderEngines <= 16);
                    assert(maxShaderArraysPerEngine == 1);
                    cuMask[se][0] = devinfo.cu_bitmap[se % 4][se / 4];
                }
                else
                {
                    assert(maxShaderEngines <= 4);
                    assert(se < 4 && sa < 4);
                    cuMask[se][sa] = devinfo.cu_bitmap[se][sa];
                }
                numCu += __builtin_popcount(cuMask[se][sa]);
            }
        }
    }

    void Info::identifyEnabledShaderEngines(uint32_t gfxMajor, uint32_t gfxMinor)
    {
        numShaderEngines = maxShaderEngines;
        if (isGfxAtLeast(gfxMajor, gfxMinor, 10, 3) && maxShaderEngines > 1)
        {
            enabledSeMask = 0;
            for (uint32_t se = 0; se < maxShaderEngines; ++se)
            {
                for (uint32_t sa = 0; sa < maxShaderArraysPerEngine; ++sa)
                {
                    if (cuMask[se][sa])
                    {
                        enabledSeMask |= (1u << se);
                        break;
                    }
                }
            }
            numShaderEngines = __builtin_popcount(enabledSeMask);

            if (gfxMajor >= 12)
            {
                const uint32_t rbPerSe = numRenderBackends / maxShaderEngines;
                for (uint32_t se = 0; se < maxShaderEngines; ++se)
                {
                    if (!(enabledSeMask & (1u << se)))
                    {
                        const uint64_t rbMask = rbPerSe >= 64 ? ~0ull : ((1ull << rbPerSe) - 1);
                        enabledRenderBackendPipesMask &= ~(rbMask << (se * rbPerSe));
                    }
                }
            }
        }
        numRenderBackendPipesEnabled = bitCount(enabledRenderBackendPipesMask);
        tccRbNonCoherent = gfxMajor < 12 && numTccBlocks &&
                           (numTccBlocks & (numTccBlocks - 1)) &&
                           numRenderBackendPipesEnabled != numTccBlocks;
    }

    void Info::calculateCuDistribution(uint32_t gfxMajor)
    {
        const uint32_t cuGroup = gfxMajor >= 10 ? 2 : 1;
        const uint32_t totalShaderArrays = numShaderEngines * maxShaderArraysPerEngine;
        if (totalShaderArrays)
        {
            maxGoodCuPerSa = ((numCu + totalShaderArrays * cuGroup - 1) /
                              (totalShaderArrays * cuGroup)) *
                             cuGroup;
            minGoodCuPerSa = (numCu / (totalShaderArrays * cuGroup)) * cuGroup;
        }
        lateAllocWave64 = (minGoodCuPerSa <= 4) ? 2 : (minGoodCuPerSa - 2) * 4;
        cuMaskVs = (lateAllocWave64 > 2) ? 0xfffe : 0xffff;
    }

    void Info::setGraphicsIbPadding()
    {
        const IpLevel &gfx = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        gfxIbPadWithType2 = gfx.major == 6;
    }

    void Info::setDisplayDccOptions()
    {
        const IpLevel &gfx = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        if (gfx.major >= 11 && gfx.major < 12)
            useDisplayDccWithRetileBlit = numCu >= 4;
        else if (gfx.major == 10 && gfx.minor == 3)
            useDisplayDccWithRetileBlit = numCu > 4;
        else if (gfx.major == 9 && !hasDedicatedVram)
        {
            if (numRenderBackends == 1)
                useDisplayDccUnaligned = true;
            else
                useDisplayDccWithRetileBlit = numCu > 4;
        }
    }

    void Info::fillParameterCacheInfo()
    {
        const IpLevel &gfx = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        const uint32_t gfxMajor = gfx.major;
        if (gfxMajor >= 12)
            return;
        if (gfxMajor >= 11)
        {
            parameterCacheLines = 1024;
            primitiveBufferBatchMaxAllocationCount = 16;
            return;
        }
        if (gfxMajor < 9 || !hasGraphics)
            return;

        switch (chip)
        {
        case Chip::Vega10:
        case Chip::Vega12:
        case Chip::Vega20:
            parameterCacheLines = 2048;
            break;
        case Chip::Raven:
        case Chip::Raven2:
        case Chip::Renoir:
        case Chip::Navi10:
        case Chip::Navi12:
        case Chip::Gfx1013:
        case Chip::Navi21:
        case Chip::Navi22:
        case Chip::Navi23:
            parameterCacheLines = 1024;
            break;
        case Chip::Navi14:
        case Chip::Navi24:
            parameterCacheLines = 512;
            break;
        case Chip::VanGogh:
        case Chip::Rembrandt:
        case Chip::RaphaelMendocino:
            parameterCacheLines = 256;
            break;
        default:
            assert(false && "Unknown parameter-cache size for GFX9+ chip");
            break;
        }

        if (gfxMajor >= 10)
            primitiveBufferBatchMaxAllocationCount = parameterCacheLines / 3;
        else if (maxShaderEngines)
            primitiveBufferBatchMaxAllocationCount =
                std::min(128u, parameterCacheLines / (4 * maxShaderEngines));
    }

    void Info::fillTilingInfo()
    {
        const IpLevel &gfx = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        if (!hasGraphics && chip >= Chip::Gfx940)
            gbAddrConfig = 0;

        if (gfx.major >= 9)
        {
            numTilePipes = getTilePipeCount(gbAddrConfig);
            return;
        }

        const uint32_t pipeConfig = getLegacyPipeConfig(gbTileMode[Color2dTileModeIndex]);
        numTilePipes = numPipesFromLegacyPipeConfig(pipeConfig);
    }

    void Info::fillFeatureInfo(const drm_amdgpu_info_device &devinfo)
    {
        const IpLevel &gfx = hasGraphics ? graphicsIpInfo().level : computeIpInfo().level;
        const uint32_t gfxMajor = gfx.major;
        const uint32_t gfxMinor = gfx.minor;
        const bool isGfxAtLeast7 = gfxMajor >= 7;
        const bool isGfxAtLeast8 = gfxMajor >= 8;
        const bool isGfxAtLeast9 = gfxMajor >= 9;
        const bool isGfxAtLeast10 = gfxMajor >= 10;
        const bool isGfxAtLeast10_3 = isGfxAtLeast(gfxMajor, gfxMinor, 10, 3);
        const bool isGfxAtLeast11 = gfxMajor >= 11;
        const bool isGfxAtLeast12 = gfxMajor >= 12;
        const bool isGfxBefore11 = gfxMajor < 11;

        hasVirtualMemory = true;
        hasUserptr = !isVirtio;
        hasSyncobj = true;
        hasFenceToHandle = true;
        hasEqaaSurfaceAllocator = !isGfxAtLeast11;
        cpdmaPrefetchWritesMemory = gfxMajor <= 8;
        cpDmaSupportsSparse = isGfxAtLeast10;

        hasSparse = chip >= Chip::Polaris10;
        hasSparseImage3d = isGfxAtLeast7;
        hasSparseImageStandard3d = isGfxAtLeast9;
        hasSparseUnalignedMipSize = isGfxAtLeast7;

        hasGpuvmFaultQuery = drmMinorVersion >= 55;
        hasTmzSupport = (devinfo.ids_flags & AMDGPU_IDS_FLAGS_TMZ) != 0;
        hasTrapHandlerSupport = gfxMajor == 8;
        hasClearState = isGfxAtLeast7 && isGfxBefore11;
        hasDistributedTessellation = isGfxAtLeast10 ||
                                     (isGfxAtLeast8 && maxShaderEngines >= 2);

        hasDccConstantEncode = chip == Chip::Raven2 || chip == Chip::Renoir || isGfxAtLeast10;
        hasTcCompatibleHtile = isGfxAtLeast8 && !isGfxAtLeast12 &&
                               chip != Chip::Tonga && chip != Chip::Iceland;
        hasEtcSupport = chip == Chip::Stoney || chip == Chip::Vega10 ||
                        chip == Chip::Raven || chip == Chip::Raven2;

        hasRbPlus = chip == Chip::Stoney || isGfxAtLeast9;
        rbPlusAllowed = hasRbPlus &&
                        (chip == Chip::Stoney || chip == Chip::Vega12 ||
                         chip == Chip::Raven || chip == Chip::Raven2 ||
                         chip == Chip::Renoir || isGfxAtLeast10_3);

        hasOutOfOrderRasterization = gfxMajor >= 8 && gfxMajor <= 9 && maxShaderEngines >= 2;
        hasLoadContextRegisterPacket = isGfxAtLeast9 ||
                                       (gfxMajor == 8 && microengineFirmwareFeature >= 41);
        has32BitPredication = isGfxAtLeast11 ||
                              (isGfxAtLeast10 && microengineFirmwareFeature >= 32) ||
                              (gfxMajor == 9 && microengineFirmwareFeature >= 52);

        sdmaSupportsSparse = static_cast<uint32_t>(sdmaIpVersion) >= MakeSdmaIpVersion(4, 0);
        sdmaSupportsCompression = static_cast<uint32_t>(sdmaIpVersion) >= MakeSdmaIpVersion(5, 0) &&
                                  chip != Chip::Navi10 && chip != Chip::Gfx1013;
        canChainIb2 = isGfxAtLeast7;
        hasCpDma = hasGraphics || chip < Chip::Gfx940;

        gfx12SupportsDisplayDcc = isGfxAtLeast12 && drmMinorVersion >= 58;
        gfx12SupportsDccWriteCompressDisable = isGfxAtLeast12 && drmMinorVersion >= 60;
        hasDefaultZeroVramSupport = drmMinorVersion >= 59;
        hasImageOpcodes = hasGraphics || chip < Chip::Gfx940;

        hasKernelQueueRegisterShadowing =
            (devinfo.ids_flags & AMDGPU_IDS_FLAGS_PREEMPTION) && isGfxBefore11 &&
            !(userqIpMask & (1u << AMDGPU_HW_IP_GFX));

        if (isGfxAtLeast12)
        {
            hasSetContextPairs = true;
            hasSetShaderPairs = true;
            hasSetUconfigPairs = true;
        }
        else if (isGfxAtLeast11 && hasDedicatedVram)
        {
            hasSetContextPairsPacked = true;
            hasSetShaderPairsPacked = hasKernelQueueRegisterShadowing;
        }
    }

    void Info::print() const
    {
        printf("GPU: %s\n", name ? name : "unknown");
        printf("Family: %u\n", family);
        printf("Graphics Level: %u.%u\n", graphicsIpInfo().level.major, graphicsIpInfo().level.minor);
        printf("Compute Level: %u.%u\n", computeIpInfo().level.major, computeIpInfo().level.minor);
        printf("Sdma Level: %u.%u\n", sdmaIpInfo().level.major, sdmaIpInfo().level.minor);
        printf("Graphics queue alignment:\n");
        printf("    Start Alignment: %llu\n", (unsigned long long)graphicsIpInfo().indirectBufferAlignment.startAlignmentBytes);
        printf("    Size Alignment: %llu\n", (unsigned long long)graphicsIpInfo().indirectBufferAlignment.sizeAlignmentDwords);
        printf("Compute queue alignment:\n");
        printf("    Start Alignment: %llu\n", (unsigned long long)computeIpInfo().indirectBufferAlignment.startAlignmentBytes);
        printf("    Size Alignment: %llu\n", (unsigned long long)computeIpInfo().indirectBufferAlignment.sizeAlignmentDwords);
        printf("Dma queue alignment:\n");
        printf("    Start Alignment: %llu\n", (unsigned long long)sdmaIpInfo().indirectBufferAlignment.startAlignmentBytes);
        printf("    Size Alignment: %llu\n", (unsigned long long)sdmaIpInfo().indirectBufferAlignment.sizeAlignmentDwords);
        printf("VRAM: %llu MB\n", (unsigned long long)(vramSizeKb / 1024));
        printf("GTT: %llu MB\n", (unsigned long long)(graphicsApertureRemappingTableSizeKb / 1024));
        printf("Integrated: %s\n", isIntegrated() ? "yes" : "no");
        printf("CUs: %u\n", numCu);
        printf("Max clock: %u MHz\n", maxGpuFreqMhz);
        printf("GFX queues: %u\n", graphicsIpInfo().numQueues);
        printf("Compute queues: %u\n", computeIpInfo().numQueues);
        printf("SDMA queues: %u\n", sdmaIpInfo().numQueues);
        printf("ME fw: %u\n", microengineFirmwareVersion);
        printf("MEC fw: %u\n", microengineComputeFirmwareVersion);
        printf("PFP fw: %u\n", prefetchParserFirmwareVersion);
        printf("Min CU/SA: %u\n", minGoodCuPerSa);
        printf("Late alloc: %u\n", lateAllocWave64);
        printf("CU mask VS: 0x%04x\n", cuMaskVs);
    }
}
