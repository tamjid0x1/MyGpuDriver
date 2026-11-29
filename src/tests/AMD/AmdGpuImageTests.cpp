#include "tests/AMD/AmdGpuImageTests.hpp"
#include "AMD/AmdGpuImage.hpp"
#include "AMD/AmdGpuAddressManager.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include "amdgpu_asic_addr.h"
#include <cstdio>
#include <cstdint>
#include <cstring>

namespace GPU::Amd::Tests
{
    static bool testLinearImage(Device &device)
    {
        printf("Test: Linear 2D Image Creation & CPU Access\n");

        ImageCreateInfo info = {};
        info.imageType = ImageType::Texture2d;
        info.format = ChannelNumberFormat::X8Y8Z8W8_Unorm;
        info.extent = {256, 256, 1};
        info.mipLevels = 1;
        info.arraySize = 1;
        info.tiling = ImageTiling::Linear;

        Image image;
        if (!image.init(*device.addressManager, info))
        {
            printf("FAIL: Failed to initialize linear Image\n");
            return false;
        }

        SubresourceLayout layout = image.getSubresourceLayout(0, 0, 0);
        printf("    Subresource (plane=0, mip=0, slice=0): offset=%llu, size=%llu, rowPitch=%llu, paddedWidth=%u, paddedHeight=%u\n",
               (unsigned long long)layout.offset,
               (unsigned long long)layout.size,
               (unsigned long long)layout.rowPitch,
               layout.paddedWidth,
               layout.paddedHeight);

        if (layout.rowPitch < 256 * 4)
        {
            printf("FAIL: Row pitch %llu is less than minimum (256 * 4 = 1024)\n", (unsigned long long)layout.rowPitch);
            image.destroy();
            return false;
        }

        // Allocate a CPU-accessible buffer to back the image
        Buffer buffer;
        buffer.init(&device);
        uint64_t requiredSize = image.getGpuMemorySize();
        uint32_t requiredAlignment = static_cast<uint32_t>(image.getGpuMemoryAlignment());

        if (!buffer.allocate(requiredSize, requiredAlignment, BufferDomain::Gtt,
                          static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                         BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAIL: Failed to allocate buffer for linear image\n");
            image.destroy();
            return false;
        }

        image.bindMemory(&buffer, 0);

        void *cpuPointer = buffer.map();
        if (!cpuPointer)
        {
            printf("FAIL: Failed to map image buffer\n");
            buffer.destroy();
            image.destroy();
            return false;
        }

        // Write a recognizable color (0xAABBCCDD) to pixel (10, 20)
        uint32_t testPixel = 0xAABBCCDD;
        uint32_t x = 10, y = 20;
        uint8_t *pixelPointer = static_cast<uint8_t *>(cpuPointer) + layout.offset + y * layout.rowPitch + x * 4;
        std::memcpy(pixelPointer, &testPixel, sizeof(testPixel));

        // Read it back
        uint32_t readBack = 0;
        std::memcpy(&readBack, pixelPointer, sizeof(readBack));

        buffer.unmap();
        buffer.destroy();
        image.destroy();

        if (readBack != testPixel)
        {
            printf("FAIL: Pixel readback mismatch: expected 0x%08X, got 0x%08X\n", testPixel, readBack);
            return false;
        }

        printf("PASS: Linear 2D Image test passed\n");
        return true;
    }

    static bool testOptimalTiledImage(Device &device)
    {
        printf("Test: Optimal Tiled 2D Image Layout (Addrlib Swizzle Selection)\n");

        ImageCreateInfo info = {};
        info.imageType = ImageType::Texture2d;
        info.format = ChannelNumberFormat::X8Y8Z8W8_Unorm;
        info.extent = {512, 512, 1};
        info.mipLevels = 1;
        info.arraySize = 1;
        info.tiling = ImageTiling::Optimal;
        info.usageFlags.colorTarget = 1;
        info.usageFlags.shaderRead = 1;

        Image image;
        if (!image.init(*device.addressManager, info))
        {
            printf("FAIL: Failed to initialize optimal tiled Image\n");
            return false;
        }

        const SubresourceInfo *subresourceInfo = image.getSubresourceInfo(0, 0, 0);
        const TileInfo *tileInfo = image.getTileInfo(0, 0, 0);

        printf("    Optimal Image: size=%llu, baseAlign=%llu, swizzleMode=%d, elementPitch=%u, tileToken=0x%08X (elemSize=%u, swizzleType=%u)\n",
               (unsigned long long)subresourceInfo->size,
               (unsigned long long)subresourceInfo->baseAlign,
               static_cast<int>(subresourceInfo->swizzleMode),
               tileInfo->elementPitch,
               subresourceInfo->tileToken.allBits,
               subresourceInfo->tileToken.bits.elementSize,
               subresourceInfo->tileToken.bits.swizzleMode);

        // Addrlib selected a tiled swizzle mode (not linear)
        if (subresourceInfo->swizzleMode == ADDR_SW_LINEAR)
        {
            printf("FAIL: Optimal tiling should not select ADDR_SW_LINEAR\n");
            image.destroy();
            return false;
        }

        // Test createAndBind convenience method on VRAM
        if (!image.createAndBind(device, *device.addressManager, info, BufferDomain::Vram))
        {
            printf("FAIL: createAndBind failed on VRAM\n");
            image.destroy();
            return false;
        }

        image.destroy();
        printf("PASS: Optimal Tiled 2D Image test passed\n");
        return true;
    }

    static bool testMultiMipImage(Device &device)
    {
        printf("Test: Multi-Mip Image Layout (Addrlib)\n");

        ImageCreateInfo info = {};
        info.imageType = ImageType::Texture2d;
        info.format = ChannelNumberFormat::X8Y8Z8W8_Unorm;
        info.extent = {256, 256, 1};
        info.mipLevels = 4;
        info.arraySize = 1;
        info.tiling = ImageTiling::Linear;

        Image image;
        if (!image.init(*device.addressManager, info))
        {
            printf("FAIL: Failed to initialize multi-mip Image\n");
            return false;
        }

        for (uint32_t mip = 0; mip < info.mipLevels; ++mip)
        {
            SubresourceLayout layout = image.getSubresourceLayout(0, mip, 0);

            printf("    Mip %u: offset=%llu, size=%llu, rowPitch=%llu, paddedWidth=%u, paddedHeight=%u\n",
                   mip,
                   (unsigned long long)layout.offset,
                   (unsigned long long)layout.size,
                   (unsigned long long)layout.rowPitch,
                   layout.paddedWidth,
                   layout.paddedHeight);

            if (mip > 0)
            {
                SubresourceLayout prevLayout = image.getSubresourceLayout(0, mip - 1, 0);
                if (layout.offset <= prevLayout.offset)
                {
                    printf("FAIL: Mip %u offset (%llu) is not strictly greater than previous mip offset (%llu)\n",
                           mip,
                           (unsigned long long)layout.offset,
                           (unsigned long long)prevLayout.offset);
                    image.destroy();
                    return false;
                }
            }
        }

        image.destroy();
        printf("PASS: Multi-Mip Image test passed\n");
        return true;
    }

    static bool testPlanarDepthStencilImage(Device &device)
    {
        printf("Test: Planar Depth/Stencil Image (2 Planes: D24 + S8)\n");

        ImageCreateInfo info = {};
        info.imageType = ImageType::Texture2d;
        info.format = ChannelNumberFormat::D24_Unorm_S8_Uint;
        info.extent = {256, 256, 1};
        info.mipLevels = 1;
        info.arraySize = 1;
        info.tiling = ImageTiling::Optimal;
        info.usageFlags.depthStencil = 1;

        Image image;
        if (!image.init(*device.addressManager, info))
        {
            printf("FAIL: Failed to initialize Depth/Stencil Image\n");
            return false;
        }

        if (image.getNumPlanes() != 2)
        {
            printf("FAIL: Expected 2 planes for D24S8, got %u\n", image.getNumPlanes());
            image.destroy();
            return false;
        }

        if (!image.isDepthPlane(0))
        {
            printf("FAIL: Expected plane 0 to be depth plane\n");
            image.destroy();
            return false;
        }

        if (!image.isStencilPlane(1))
        {
            printf("FAIL: Expected plane 1 to be stencil plane\n");
            image.destroy();
            return false;
        }

        const SubresourceInfo *depthSubresourceInfo = image.getSubresourceInfo(0, 0, 0);
        const SubresourceInfo *stencilSubresourceInfo = image.getSubresourceInfo(1, 0, 0);

        printf("    Plane 0 (Depth):   format=0x%02X, bitsPerTexel=%u, size=%llu, offset=%llu, swizzleMode=%d\n",
               static_cast<uint32_t>(depthSubresourceInfo->format),
               depthSubresourceInfo->bitsPerTexel,
               (unsigned long long)depthSubresourceInfo->size,
               (unsigned long long)depthSubresourceInfo->offset,
               static_cast<int>(depthSubresourceInfo->swizzleMode));

        printf("    Plane 1 (Stencil): format=0x%02X, bitsPerTexel=%u, size=%llu, offset=%llu, swizzleMode=%d\n",
               static_cast<uint32_t>(stencilSubresourceInfo->format),
               stencilSubresourceInfo->bitsPerTexel,
               (unsigned long long)stencilSubresourceInfo->size,
               (unsigned long long)stencilSubresourceInfo->offset,
               static_cast<int>(stencilSubresourceInfo->swizzleMode));

        if (depthSubresourceInfo->bitsPerTexel != 32 || stencilSubresourceInfo->bitsPerTexel != 8)
        {
            printf("FAIL: Expected depth bitsPerTexel=32, stencil bitsPerTexel=8\n");
            image.destroy();
            return false;
        }

        image.destroy();
        printf("PASS: Planar Depth/Stencil Image test passed\n");
        return true;
    }

    static bool testMultiArchitectureAddressManager(Device &device)
    {
        printf("Test: Multi-Architecture AddressManager Polymorphism & Swizzle Logic\n");

        AddressManager *addressManager = device.addressManager;
        if (!addressManager)
        {
            printf("FAIL: AddressManager instance is null\n");
            return false;
        }

        printf("    Detected GPU GraphicsIp Major: %u (isGraphics9=%s, isGraphics10=%s, isGraphics11=%s)\n",
               addressManager->getGraphicsIpMajor(),
               addressManager->isGraphics9() ? "true" : "false",
               addressManager->isGraphics10() ? "true" : "false",
               addressManager->isGraphics11() ? "true" : "false");

        if (addressManager->getGraphicsIpMajor() != device.info.graphicsIpInfo.level.major)
        {
            printf("FAIL: Mismatched GraphicsIp major version\n");
            return false;
        }

        // Test block size calculations across hardware generations
        if (addressManager->getBlockSize(ADDR_SW_64KB_S) != 65536)
        {
            printf("FAIL: Expected 64KB block size for ADDR_SW_64KB_S\n");
            return false;
        }
        if (addressManager->getBlockSize(ADDR_SW_4KB_S) != 4096)
        {
            printf("FAIL: Expected 4KB block size for ADDR_SW_4KB_S\n");
            return false;
        }
        if (addressManager->getBlockSize(ADDR_SW_256B_S) != 256)
        {
            printf("FAIL: Expected 256B block size for ADDR_SW_256B_S\n");
            return false;
        }

        // Test thin swizzle check
        if (!addressManager->isThin(ADDR_SW_LINEAR))
        {
            printf("FAIL: Linear mode should always be thin\n");
            return false;
        }

        // Test hardware register swizzle mode enum mapping
        uint32_t hwSwizzleLinear = addressManager->getHardwareSwizzleMode(ADDR_SW_LINEAR);
        uint32_t hwSwizzle64KbS = addressManager->getHardwareSwizzleMode(ADDR_SW_64KB_S);
        printf("    Hardware Swizzle Enum: SW_LINEAR=0x%X, SW_64KB_S=0x%X\n", hwSwizzleLinear, hwSwizzle64KbS);

        if (hwSwizzleLinear != 0x00 || hwSwizzle64KbS != 0x09)
        {
            printf("FAIL: Incorrect HW swizzle mode translation\n");
            return false;
        }

        printf("PASS: Multi-Architecture AddressManager test passed\n");
        return true;
    }

    // Exercises the GFX10 / GFX11 code paths that cannot run on the GFX9 test hardware. These helpers
    // are pure functions of the detected generation, so they can be verified without an addrlib handle.
    static bool testMultiGenerationAddressManagerLogic()
    {
        printf("Test: Multi-Generation AddressManager Logic (GFX9 / GFX10 / GFX11)\n");

        AddressManager2 graphics9;
        graphics9.init(9);
        AddressManager2 graphics10;
        graphics10.init(10);
        AddressManager2 graphics11;
        graphics11.init(11);

        if (!(graphics9.isGraphics9() && graphics10.isGraphics10() && graphics11.isGraphics11()) ||
            !(graphics10.isGraphics10Plus() && graphics11.isGraphics10Plus()) ||
            graphics9.isGraphics10Plus())
        {
            printf("FAIL: Generation predicates are incorrect\n");
            return false;
        }

        // Block-size mapping, including the GFX11-only 256KB modes.
        if (graphics9.getBlockSize(ADDR_SW_64KB_S) != 65536 ||
            graphics10.getBlockSize(ADDR_SW_4KB_S_X) != 4096 ||
            graphics11.getBlockSize(ADDR_SW_256KB_Z_X) != 262144)
        {
            printf("FAIL: Block-size mapping is incorrect\n");
            return false;
        }

        // Thin-swizzle rules changed between GFX9 and GFX10+.
        if (!graphics9.isThin(ADDR_SW_64KB_D) || graphics9.isThin(ADDR_SW_64KB_Z))
        {
            printf("FAIL: GFX9 thin-swizzle rule is incorrect\n");
            return false;
        }
        if (!graphics10.isThin(ADDR_SW_64KB_Z) || graphics10.isThin(ADDR_SW_64KB_D))
        {
            printf("FAIL: GFX10 thin-swizzle rule is incorrect\n");
            return false;
        }

        // Hardware register enum translation (values from graphics9_plus_merged_enum.h).
        if (graphics11.getHardwareSwizzleMode(ADDR_SW_256KB_Z_X) != 0x1C ||
            graphics11.getHardwareSwizzleMode(ADDR_SW_256KB_R_X) != 0x1F)
        {
            printf("FAIL: GFX11 256KB HW swizzle-mode translation is incorrect\n");
            return false;
        }
        if (graphics9.getHardwareSwizzleMode(ADDR_SW_VAR_Z_X) != 0x1C ||
            graphics10.getHardwareSwizzleMode(ADDR_SW_64KB_S_X) != 0x19)
        {
            printf("FAIL: GFX9/GFX10 HW swizzle-mode translation is incorrect\n");
            return false;
        }

        // Static helpers shared by every generation.
        // 2D is always compatible; for 3D only the thin Z/R XOR modes are compatible.
        if (AddressManager2::isNonBlockCompressedViewCompatible(ADDR_SW_64KB_D_X, ImageType::Texture3d) ||
            !AddressManager2::isNonBlockCompressedViewCompatible(ADDR_SW_64KB_Z_X, ImageType::Texture3d) ||
            !AddressManager2::isNonBlockCompressedViewCompatible(ADDR_SW_LINEAR, ImageType::Texture2d))
        {
            printf("FAIL: isNonBlockCompressedViewCompatible is incorrect\n");
            return false;
        }
        if (AddressManager2::getMicroSwizzle(ADDR_SW_64KB_Z_X) != ADDR_SW_Z)
        {
            printf("FAIL: getMicroSwizzle is incorrect\n");
            return false;
        }

        ADDR2_SWMODE_SET swizzleModeSet = {};
        swizzleModeSet.value = (1u << ADDR_SW_64KB_S_X);
        if (!AddressManager2::isValidToOverride(ADDR_SW_64KB_S_X, swizzleModeSet) ||
            AddressManager2::isValidToOverride(ADDR_SW_4KB_S, swizzleModeSet))
        {
            printf("FAIL: isValidToOverride is incorrect\n");
            return false;
        }

        printf("    Verified GFX9/GFX10/GFX11 block sizes, thin rules, and HW swizzle mappings\n");
        printf("PASS: Multi-Generation AddressManager logic test passed\n");
        return true;
    }

    static bool testAddressManager1Creation(Device &device)
    {
        printf("Test: AddressManager1 Creation & GFX8 Image Layout (Addrlib1)\n");

        // Build a synthetic GFX8 (Polaris) descriptor. The real device is GFX9, but AddressManager1 must be selected
        // and must be able to drive AddrLib1 for legacy hardware.
        Info info = device.info;
        info.graphicsIpInfo.level.major = 8;
        info.family                = FAMILY_POLARIS;
        info.chipRevision          = 0;
        info.gbAddrConfig          = 0;

        AddressManager *addressManager = AddressManager::create(info);
        if (addressManager == nullptr)
        {
            printf("FAIL: AddressManager::create returned null\n");
            return false;
        }
        if (dynamic_cast<AddressManager1*>(addressManager) == nullptr)
        {
            printf("FAIL: AddressManager::create did not select AddressManager1 for GFX8\n");
            delete addressManager;
            return false;
        }
        if (!addressManager->init(info))
        {
            printf("FAIL: AddressManager1::init failed\n");
            addressManager->destroy();
            delete addressManager;
            return false;
        }

        ImageCreateInfo createInfo = {};
        createInfo.imageType = ImageType::Texture2d;
        createInfo.format    = ChannelNumberFormat::X8Y8Z8W8_Unorm;
        createInfo.extent    = { 64, 64, 1 };
        createInfo.mipLevels = 3;
        createInfo.tiling    = ImageTiling::Optimal;

        Image image;
        if (!image.init(*addressManager, createInfo))
        {
            printf("FAIL: AddressManager1 failed to initialize an optimal 2D Image\n");
            addressManager->destroy();
            delete addressManager;
            return false;
        }

        const SubresourceInfo* subresourceInfo = image.getSubresourceInfo(0, 0, 0);
        if ((subresourceInfo == nullptr) || (subresourceInfo->baseAlign == 0) || (subresourceInfo->size == 0) ||
            (subresourceInfo->actualExtentTexels.width < 64) || (subresourceInfo->actualExtentTexels.height < 64))
        {
            printf("FAIL: AddressManager1 produced invalid subresource info\n");
            image.destroy();
            addressManager->destroy();
            delete addressManager;
            return false;
        }

        if ((image.getTileInfoRaw(0, 0, 0) == nullptr) || (image.getTileInfoRaw(0, 2, 0) == nullptr))
        {
            printf("FAIL: AddressManager1 tile-info storage is invalid\n");
            image.destroy();
            addressManager->destroy();
            delete addressManager;
            return false;
        }

        printf("    AddressManager1 image: size=%llu, baseAlign=%llu, actual=%ux%u, tileStride=%u\n",
               (unsigned long long)image.getGpuMemorySize(),
               (unsigned long long)image.getGpuMemoryAlignment(),
               subresourceInfo->actualExtentTexels.width,
               subresourceInfo->actualExtentTexels.height,
               addressManager->getTileInfoStride());

        image.destroy();
        addressManager->destroy();
        delete addressManager;

        printf("PASS: AddressManager1 creation and GFX8 image layout succeeded\n");
        return true;
    }

    void runAllImageTests(Device &device)
    {
        printf("--- Running Image (Addrlib) Tests ---\n");
        bool allPass = true;
        allPass &= testLinearImage(device);
        allPass &= testOptimalTiledImage(device);
        allPass &= testMultiMipImage(device);
        allPass &= testPlanarDepthStencilImage(device);
        allPass &= testMultiArchitectureAddressManager(device);
        allPass &= testMultiGenerationAddressManagerLogic();
        allPass &= testAddressManager1Creation(device);

        if (allPass)
            printf("--- All Image Tests Passed! ---\n\n");
        else
            printf("--- Some Image Tests FAILED! ---\n\n");
    }
}
