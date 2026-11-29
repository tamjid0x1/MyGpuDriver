#pragma once

#include "addrinterface.h"
#include <cstdint>

namespace GPU
{
    namespace Amd
    {
        // Channel number format.
        enum class ChannelNumberFormat : uint32_t
        {
            Undefined        = 0x0,

            // 8-bit formats
            X8_Unorm         = 0xE,
            X8_Snorm         = 0xF,
            X8_Uint          = 0x12,
            X8_Sint          = 0x13,
            A8_Unorm         = 0x15,

            // 16-bit formats
            X8Y8_Unorm       = 0x18,
            X8Y8_Snorm       = 0x19,
            X8Y8_Uint        = 0x1C,
            X8Y8_Sint        = 0x1D,
            X16_Unorm        = 0x27,
            X16_Snorm        = 0x28,
            X16_Uint         = 0x2B,
            X16_Sint         = 0x2C,
            X16_Float        = 0x2E,

            // 32-bit formats
            X8Y8Z8W8_Unorm   = 0x20,
            X8Y8Z8W8_Snorm   = 0x21,
            X8Y8Z8W8_Uint    = 0x24,
            X8Y8Z8W8_Sint    = 0x25,
            X8Y8Z8W8_Srgb    = 0x26,
            X16Y16_Unorm     = 0x31,
            X16Y16_Snorm     = 0x32,
            X16Y16_Uint      = 0x35,
            X16Y16_Sint      = 0x36,
            X16Y16_Float     = 0x38,
            X32_Uint         = 0x3D,
            X32_Sint         = 0x3E,
            X32_Float        = 0x3F,

            // 64-bit formats
            X16Y16Z16W16_Unorm = 0x42,
            X16Y16Z16W16_Snorm = 0x43,
            X16Y16Z16W16_Uint  = 0x46,
            X16Y16Z16W16_Sint  = 0x47,
            X16Y16Z16W16_Float = 0x49,
            X32Y32_Uint        = 0x4E,
            X32Y32_Sint        = 0x4F,
            X32Y32_Float       = 0x50,

            // 96-bit formats
            X32Y32Z32_Uint     = 0x55,
            X32Y32Z32_Sint     = 0x56,
            X32Y32Z32_Float    = 0x57,

            // 128-bit formats
            X32Y32Z32W32_Uint  = 0x5C,
            X32Y32Z32W32_Sint  = 0x5D,
            X32Y32Z32W32_Float = 0x5E,

            // Depth / Stencil formats
            D16_Unorm          = 0x60,
            D32_Float          = 0x61,
            D24_Unorm_S8_Uint  = 0x62,
            D32_Float_S8_Uint  = 0x63,

            Count
        };

        // Alias Format to ChannelNumberFormat for compatibility
        using Format = ChannelNumberFormat;

        namespace Formats
        {
            inline uint32_t getBitsPerPixel(ChannelNumberFormat format)
            {
                switch (format)
                {
                case ChannelNumberFormat::X8_Unorm:
                case ChannelNumberFormat::X8_Snorm:
                case ChannelNumberFormat::X8_Uint:
                case ChannelNumberFormat::X8_Sint:
                case ChannelNumberFormat::A8_Unorm:
                    return 8;

                case ChannelNumberFormat::X8Y8_Unorm:
                case ChannelNumberFormat::X8Y8_Snorm:
                case ChannelNumberFormat::X8Y8_Uint:
                case ChannelNumberFormat::X8Y8_Sint:
                case ChannelNumberFormat::X16_Unorm:
                case ChannelNumberFormat::X16_Snorm:
                case ChannelNumberFormat::X16_Uint:
                case ChannelNumberFormat::X16_Sint:
                case ChannelNumberFormat::X16_Float:
                case ChannelNumberFormat::D16_Unorm:
                    return 16;

                case ChannelNumberFormat::X8Y8Z8W8_Unorm:
                case ChannelNumberFormat::X8Y8Z8W8_Snorm:
                case ChannelNumberFormat::X8Y8Z8W8_Uint:
                case ChannelNumberFormat::X8Y8Z8W8_Sint:
                case ChannelNumberFormat::X8Y8Z8W8_Srgb:
                case ChannelNumberFormat::X16Y16_Unorm:
                case ChannelNumberFormat::X16Y16_Snorm:
                case ChannelNumberFormat::X16Y16_Uint:
                case ChannelNumberFormat::X16Y16_Sint:
                case ChannelNumberFormat::X16Y16_Float:
                case ChannelNumberFormat::X32_Uint:
                case ChannelNumberFormat::X32_Sint:
                case ChannelNumberFormat::X32_Float:
                case ChannelNumberFormat::D32_Float:
                case ChannelNumberFormat::D24_Unorm_S8_Uint:
                    return 32;

                case ChannelNumberFormat::X16Y16Z16W16_Unorm:
                case ChannelNumberFormat::X16Y16Z16W16_Snorm:
                case ChannelNumberFormat::X16Y16Z16W16_Uint:
                case ChannelNumberFormat::X16Y16Z16W16_Sint:
                case ChannelNumberFormat::X16Y16Z16W16_Float:
                case ChannelNumberFormat::X32Y32_Uint:
                case ChannelNumberFormat::X32Y32_Sint:
                case ChannelNumberFormat::X32Y32_Float:
                case ChannelNumberFormat::D32_Float_S8_Uint:
                    return 64;

                case ChannelNumberFormat::X32Y32Z32_Uint:
                case ChannelNumberFormat::X32Y32Z32_Sint:
                case ChannelNumberFormat::X32Y32Z32_Float:
                    return 96;

                case ChannelNumberFormat::X32Y32Z32W32_Uint:
                case ChannelNumberFormat::X32Y32Z32W32_Sint:
                case ChannelNumberFormat::X32Y32Z32W32_Float:
                    return 128;

                default:
                    return 0;
                }
            }

            inline uint32_t getBytesPerPixel(ChannelNumberFormat format)
            {
                return (getBitsPerPixel(format) + 7) / 8;
            }

            inline bool isDepthStencilOnly(ChannelNumberFormat format)
            {
                return (format == ChannelNumberFormat::D16_Unorm ||
                        format == ChannelNumberFormat::D32_Float ||
                        format == ChannelNumberFormat::D24_Unorm_S8_Uint ||
                        format == ChannelNumberFormat::D32_Float_S8_Uint);
            }

            inline bool hasDepthPlane(ChannelNumberFormat format)
            {
                return isDepthStencilOnly(format);
            }

            inline bool hasStencilPlane(ChannelNumberFormat format)
            {
                return (format == ChannelNumberFormat::D24_Unorm_S8_Uint ||
                        format == ChannelNumberFormat::D32_Float_S8_Uint ||
                        format == ChannelNumberFormat::X8_Uint);
            }

            inline uint32_t getPlaneCount(ChannelNumberFormat format)
            {
                if (format == ChannelNumberFormat::D24_Unorm_S8_Uint ||
                    format == ChannelNumberFormat::D32_Float_S8_Uint)
                {
                    return 2; // Plane 0 = Depth, Plane 1 = Stencil
                }
                return 1;
            }

            // None of the formats currently exposed by this driver are block-compressed; the helper
            // exists for addrlib-facing code.
            inline bool isBlockCompressed(ChannelNumberFormat /*format*/)
            {
                return false;
            }

            // None of the formats currently exposed by this driver are macro-pixel-packed, so this
            // conservatively returns false.
            inline bool isMacroPixelPacked(ChannelNumberFormat /*format*/)
            {
                return false;
            }

            // RGB-only macro-pixel-packed check.
            inline bool isMacroPixelPackedRgbOnly(ChannelNumberFormat format)
            {
                return isMacroPixelPacked(format);
            }

            // None of the formats currently exposed by this driver are YUV, but the helper exists
            // for the AddressManager2 override branches.
            inline bool isYuv(ChannelNumberFormat /*format*/)
            {
                return false;
            }

            // Planar YUV check.
            inline bool isYuvPlanar(ChannelNumberFormat format)
            {
                return isYuv(format);
            }

            // Packed YUV check.
            inline bool isYuvPacked(ChannelNumberFormat format)
            {
                return isYuv(format);
            }

            // Address-library format mapping.
            inline AddrFormat getAddressFormat(ChannelNumberFormat format)
            {
                switch (format)
                {
                case ChannelNumberFormat::X8_Unorm:
                case ChannelNumberFormat::X8_Snorm:
                case ChannelNumberFormat::X8_Uint:
                case ChannelNumberFormat::X8_Sint:
                case ChannelNumberFormat::A8_Unorm:
                    return ADDR_FMT_8;

                case ChannelNumberFormat::X8Y8_Unorm:
                case ChannelNumberFormat::X8Y8_Snorm:
                case ChannelNumberFormat::X8Y8_Uint:
                case ChannelNumberFormat::X8Y8_Sint:
                    return ADDR_FMT_8_8;

                case ChannelNumberFormat::X16_Unorm:
                case ChannelNumberFormat::X16_Snorm:
                case ChannelNumberFormat::X16_Uint:
                case ChannelNumberFormat::X16_Sint:
                case ChannelNumberFormat::D16_Unorm:
                    return ADDR_FMT_16;

                case ChannelNumberFormat::X16_Float:
                    return ADDR_FMT_16_FLOAT;

                case ChannelNumberFormat::X8Y8Z8W8_Unorm:
                case ChannelNumberFormat::X8Y8Z8W8_Snorm:
                case ChannelNumberFormat::X8Y8Z8W8_Uint:
                case ChannelNumberFormat::X8Y8Z8W8_Sint:
                case ChannelNumberFormat::X8Y8Z8W8_Srgb:
                    return ADDR_FMT_8_8_8_8;

                case ChannelNumberFormat::X16Y16_Unorm:
                case ChannelNumberFormat::X16Y16_Snorm:
                case ChannelNumberFormat::X16Y16_Uint:
                case ChannelNumberFormat::X16Y16_Sint:
                    return ADDR_FMT_16_16;

                case ChannelNumberFormat::X16Y16_Float:
                    return ADDR_FMT_16_16_FLOAT;

                case ChannelNumberFormat::X32_Uint:
                case ChannelNumberFormat::X32_Sint:
                    return ADDR_FMT_32;

                case ChannelNumberFormat::X32_Float:
                case ChannelNumberFormat::D32_Float:
                    return ADDR_FMT_32_FLOAT;

                case ChannelNumberFormat::D24_Unorm_S8_Uint:
                    return ADDR_FMT_24_8;

                case ChannelNumberFormat::X16Y16Z16W16_Unorm:
                case ChannelNumberFormat::X16Y16Z16W16_Snorm:
                case ChannelNumberFormat::X16Y16Z16W16_Uint:
                case ChannelNumberFormat::X16Y16Z16W16_Sint:
                    return ADDR_FMT_16_16_16_16;

                case ChannelNumberFormat::X16Y16Z16W16_Float:
                    return ADDR_FMT_16_16_16_16_FLOAT;

                case ChannelNumberFormat::X32Y32_Uint:
                case ChannelNumberFormat::X32Y32_Sint:
                    return ADDR_FMT_32_32;

                case ChannelNumberFormat::X32Y32_Float:
                    return ADDR_FMT_32_32_FLOAT;

                case ChannelNumberFormat::X32Y32Z32_Uint:
                case ChannelNumberFormat::X32Y32Z32_Sint:
                    return ADDR_FMT_32_32_32;

                case ChannelNumberFormat::X32Y32Z32_Float:
                    return ADDR_FMT_32_32_32_FLOAT;

                case ChannelNumberFormat::X32Y32Z32W32_Uint:
                case ChannelNumberFormat::X32Y32Z32W32_Sint:
                    return ADDR_FMT_32_32_32_32;

                case ChannelNumberFormat::X32Y32Z32W32_Float:
                    return ADDR_FMT_32_32_32_32_FLOAT;

                default:
                    return ADDR_FMT_INVALID;
                }
            }
        } // namespace Formats
    }
}
