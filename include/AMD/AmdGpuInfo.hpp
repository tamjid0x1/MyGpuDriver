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
        struct IpLevel
        {
            uint32_t major = 0;
            uint32_t minor = 0;
            uint32_t stepping = 0;
        };

        struct IpIndirectBufferAlignment{
            uint64_t startAlignmentBytes = 0;
            uint64_t sizeAlignmentDwords = 0;
        };

        struct IpInfo{
            IpLevel level;
            IpIndirectBufferAlignment indirectBufferAlignment;
            uint32_t availableRingCount;
            uint32_t availableRingMask;
        };

        struct Info
        {
            /* GPU identity */
            const char *name;
            uint32_t pciDeviceId;
            uint32_t family;
            uint32_t chipRevision;
            uint32_t externalRevision;

            /* Memory */
            uint64_t vramSizeKb;
            uint64_t graphicsApertureRemappingTableSizeKb;
            uint64_t virtualAddressMax;
            bool hasDedicatedVram;

            /* Topology & Compute units */
            uint32_t numCu;
            uint32_t numCuPerSh;
            uint32_t maxShaderEngines;
            uint32_t maxShaderArraysPerEngine;

            /* Render Backends - critical for GFX10+ */
            uint32_t numRenderBackendPipes;
            uint64_t enabledRenderBackendPipesMask;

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

            /* GFX10/11+ specifics */
            uint32_t primitiveAssemblyScanConverterTileSteeringOverride;
            uint32_t gl2CacheSizeKb;
            uint32_t mallSizeMb; // Infinity Cache

            /* DRM version */
            uint32_t drmMajorVersion;
            uint32_t drmMinorVersion;

            bool query(int fd, amdgpu_device_handle dev);
            void print() const;

            IpInfo gfxIpInfo = {};
            IpInfo computeIpInfo = {};
            IpInfo sdmaIpInfo = {};

            bool isIntegrated() const;

        private:
            bool queryGpuInfo(amdgpu_device_handle dev);
            bool queryDeviceInfo(amdgpu_device_handle dev, drm_amdgpu_info_device &devinfo);
            bool queryMemoryInfo(amdgpu_device_handle dev);
            bool queryQueueInfo(amdgpu_device_handle dev);
            bool queryFirmwareVersions(amdgpu_device_handle dev);
            void computeUnitCount(const drm_amdgpu_info_device &devinfo);
        };
    }
}