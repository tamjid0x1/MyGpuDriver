#pragma once
#include <cstdint>

namespace GPU
{
    enum class Vendor
    {
        Unknown,
        Amd,
        Intel,
        Nvidia
    };

    constexpr uint32_t AmdVendorId = 0x1002;
    constexpr uint32_t IntelVendorId = 0x8086;
    constexpr uint32_t NvidiaVendorId = 0x10DE;

    struct PciInfo
    {
        uint16_t vendorId = 0;
        uint16_t deviceId = 0;
        uint16_t subVendorId = 0;
        uint16_t subDeviceId = 0;
        uint8_t revisionId = 0;
    };

    const char *vendorToString(GPU::Vendor v);
}