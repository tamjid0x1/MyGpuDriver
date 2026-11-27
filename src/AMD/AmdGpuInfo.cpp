#include "AMD/AmdGpuInfo.hpp"
#include <cstdio>

namespace GPU::Amd
{
    bool Info::isIntegrated() const
    {
        return !hasDedicatedVram;
    }

    bool Info::query(int fd, amdgpu_device_handle dev)
    {
        (void)fd;

        drm_amdgpu_info_device devinfo = {};

        if (!queryGpuInfo(dev))
            return false;
        if (!queryDeviceInfo(dev, devinfo))
            return false;
        if (!queryMemoryInfo(dev))
            return false;
        if (!queryQueueInfo(dev))
            return false;
        if (!queryFirmwareVersions(dev))
            return false;

        computeUnitCount(devinfo);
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
        hasDedicatedVram = !(devinfo.ids_flags & AMDGPU_IDS_FLAGS_FUSION);
        maxShaderEngines = devinfo.num_shader_engines;
        maxShaderArraysPerEngine = devinfo.num_shader_arrays_per_engine;
        maxGpuFreqMhz = devinfo.max_engine_clock / 1000;
        numRenderBackendPipes = devinfo.num_rb_pipes;
        enabledRenderBackendPipesMask = devinfo.enabled_rb_pipes_mask |
                                        ((uint64_t)devinfo.enabled_rb_pipes_mask_hi << 32);
        primitiveAssemblyScanConverterTileSteeringOverride = devinfo.pa_sc_tile_steering_override;
        gl2CacheSizeKb = devinfo.gl2c_cache_size; // only set on gfx11+
        virtualAddressMax = devinfo.virtual_address_max;
        return true;
    }

    bool Info::queryMemoryInfo(amdgpu_device_handle dev)
    {
        struct drm_amdgpu_memory_info meminfo = {};
        if (amdgpu_query_info(dev, AMDGPU_INFO_MEMORY, sizeof(meminfo), &meminfo))
        {
            fprintf(stderr, "amd_gpu_info: failed to query memory info\n");
            return false;
        }

        vramSizeKb = meminfo.vram.total_heap_size / 1024;
        graphicsApertureRemappingTableSizeKb = meminfo.gtt.total_heap_size / 1024;
        return true;
    }

    bool Info::queryQueueInfo(amdgpu_device_handle dev)
    {
        struct drm_amdgpu_info_hw_ip gfxIp = {};
        struct drm_amdgpu_info_hw_ip computeIp = {};
        struct drm_amdgpu_info_hw_ip sdmaIp = {};

        if (amdgpu_query_hw_ip_info(dev, AMDGPU_HW_IP_GFX, 0, &gfxIp) < 0){
            return false;
        }
        if (amdgpu_query_hw_ip_info(dev, AMDGPU_HW_IP_COMPUTE, 0, &computeIp) < 0){
            return false;
        }
        if (amdgpu_query_hw_ip_info(dev, AMDGPU_HW_IP_DMA, 0, &sdmaIp) < 0){
            return false;
        }

        gfxIpInfo.level.major = gfxIp.hw_ip_version_major;
        gfxIpInfo.level.minor = gfxIp.hw_ip_version_minor;
        gfxIpInfo.indirectBufferAlignment.startAlignmentBytes = gfxIp.ib_start_alignment;
        gfxIpInfo.indirectBufferAlignment.sizeAlignmentDwords = gfxIp.ib_size_alignment;
        computeIpInfo.level.major = computeIp.hw_ip_version_major;
        computeIpInfo.level.minor = computeIp.hw_ip_version_minor;
        computeIpInfo.indirectBufferAlignment.startAlignmentBytes = computeIp.ib_start_alignment;
        computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords = computeIp.ib_size_alignment;
        sdmaIpInfo.level.major = sdmaIp.hw_ip_version_major;
        sdmaIpInfo.level.minor = sdmaIp.hw_ip_version_minor;
        sdmaIpInfo.indirectBufferAlignment.startAlignmentBytes = sdmaIp.ib_start_alignment;
        sdmaIpInfo.indirectBufferAlignment.sizeAlignmentDwords = sdmaIp.ib_size_alignment;

        gfxIpInfo.availableRingCount = __builtin_popcount(gfxIp.available_rings);
        gfxIpInfo.availableRingMask = gfxIp.available_rings;
        computeIpInfo.availableRingCount = __builtin_popcount(computeIp.available_rings);
        computeIpInfo.availableRingMask = computeIp.available_rings;
        sdmaIpInfo.availableRingCount = __builtin_popcount(sdmaIp.available_rings);
        sdmaIpInfo.availableRingMask = sdmaIp.available_rings;
        return true;
    }

    bool Info::queryFirmwareVersions(amdgpu_device_handle dev)
    {
        uint32_t meFeature = 0, mecFeature = 0, pfpFeature = 0;

        if (amdgpu_query_firmware_version(dev, AMDGPU_INFO_FW_GFX_ME, 0, 0, &microengineFirmwareVersion, &meFeature) < 0){
            return false;
        }
        if (amdgpu_query_firmware_version(dev, AMDGPU_INFO_FW_GFX_MEC, 0, 0, &microengineComputeFirmwareVersion, &mecFeature) < 0){
            return false;
        }
        if (amdgpu_query_firmware_version(dev, AMDGPU_INFO_FW_GFX_PFP, 0, 0, &prefetchParserFirmwareVersion, &pfpFeature) < 0){
            return false;
        }
        return true;
    }

    // Shader array count is checked non-zero in queryDeviceInfo, so the division is safe
    void Info::computeUnitCount(const drm_amdgpu_info_device &devinfo)
    {
        numCu = 0;
        for (uint32_t shaderEngine = 0; shaderEngine < maxShaderEngines; shaderEngine++){
            for (uint32_t shaderArray = 0; shaderArray < maxShaderArraysPerEngine; shaderArray++){
                numCu += __builtin_popcount(devinfo.cu_bitmap[shaderEngine][shaderArray]);
            }
        }

        minGoodCuPerSa = numCu / (maxShaderEngines * maxShaderArraysPerEngine);
        lateAllocWave64 = (minGoodCuPerSa <= 4) ? 2 : (minGoodCuPerSa - 2) * 4;
        cuMaskVs = (lateAllocWave64 > 2) ? 0xfffe : 0xffff;
    }

    void Info::print() const
    {
        printf("GPU: %s\n", name ? name : "unknown");
        printf("Family: %u\n", family);
        printf("Gfx Level: %u.%u\n", gfxIpInfo.level.major, gfxIpInfo.level.minor);
        printf("Compute Level: %u.%u\n", computeIpInfo.level.major, computeIpInfo.level.minor);
        printf("Sdma Level: %u.%u\n", sdmaIpInfo.level.major, sdmaIpInfo.level.minor);
        printf("Gfx queue alignment:\n");
        printf("    Start Alignment: %llu\n", (unsigned long long)gfxIpInfo.indirectBufferAlignment.startAlignmentBytes);
        printf("    Size Alignment: %llu\n", (unsigned long long)gfxIpInfo.indirectBufferAlignment.sizeAlignmentDwords);
        printf("Compute queue alignment:\n");
        printf("    Start Alignment: %llu\n", (unsigned long long)computeIpInfo.indirectBufferAlignment.startAlignmentBytes);
        printf("    Size Alignment: %llu\n", (unsigned long long)computeIpInfo.indirectBufferAlignment.sizeAlignmentDwords);
        printf("Dma queue alignment:\n");
        printf("    Start Alignment: %llu\n", (unsigned long long)sdmaIpInfo.indirectBufferAlignment.startAlignmentBytes);
        printf("    Size Alignment: %llu\n", (unsigned long long)sdmaIpInfo.indirectBufferAlignment.sizeAlignmentDwords);
        printf("VRAM: %llu MB\n", (unsigned long long)(vramSizeKb / 1024));
        printf("GTT: %llu MB\n", (unsigned long long)(graphicsApertureRemappingTableSizeKb / 1024));
        printf("Integrated: %s\n", isIntegrated() ? "yes" : "no");
        printf("CUs: %u\n", numCu);
        printf("Max clock: %u MHz\n", maxGpuFreqMhz);
        printf("GFX queues: %u\n", gfxIpInfo.availableRingCount);
        printf("Compute queues: %u\n", computeIpInfo.availableRingCount);
        printf("SDMA queues: %u\n", sdmaIpInfo.availableRingCount);
        printf("ME fw: %u\n", microengineFirmwareVersion);
        printf("MEC fw: %u\n", microengineComputeFirmwareVersion);
        printf("PFP fw: %u\n", prefetchParserFirmwareVersion);
        printf("Min CU/SA: %u\n", minGoodCuPerSa);
        printf("Late alloc: %u\n", lateAllocWave64);
        printf("CU mask VS: 0x%04x\n", cuMaskVs);
    }
}