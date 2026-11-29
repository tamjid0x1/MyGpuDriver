#include "AMD/AmdGpuImage.hpp"
#include "AMD/AmdGpuAddressManager.hpp"
#include "AMD/AmdGpuDevice.hpp"

#include <cstdio>
#include <cstring>
#include <algorithm>

namespace GPU::Amd
{

    // Plane format mapping for depth/stencil planar surfaces.
    void Image::determineFormatForPlane(ChannelNumberFormat *format, uint32_t plane) const
    {
        const ChannelNumberFormat baseFormat = createInfo.format;

        if (Formats::isDepthStencilOnly(baseFormat) || (createInfo.usageFlags.depthStencil != 0))
        {
            if (numPlanes > 1)
            {
                if (plane > 0)
                {
                    *format = ChannelNumberFormat::X8_Uint; // Stencil plane
                }
                else if (baseFormat == ChannelNumberFormat::D16_Unorm)
                {
                    *format = ChannelNumberFormat::X16_Unorm;
                }
                else
                {
                    *format = ChannelNumberFormat::X32_Float;
                }
                return;
            }
        }

        *format = baseFormat;
    }

    // Subresource indexing.
    uint32_t Image::calculateSubresourceId(const SubresourceId &subresource) const
    {
        const uint32_t subresourcePerPlane = createInfo.mipLevels * createInfo.arraySize;
        return (subresource.plane * subresourcePerPlane) + (subresource.mipLevel * createInfo.arraySize) + subresource.arraySlice;
    }

    uint32_t Image::calculateSubresourceId(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const
    {
        return calculateSubresourceId(SubresourceId{plane, mipLevel, arraySlice});
    }

    // Plane queries.
    bool Image::isDepthPlane(uint32_t plane) const
    {
        return (Formats::hasDepthPlane(createInfo.format) && (plane == 0));
    }

    bool Image::isStencilPlane(uint32_t plane) const
    {
        return (Formats::hasStencilPlane(createInfo.format) &&
                ((plane == 1) || (plane == 0 && createInfo.format == ChannelNumberFormat::X8_Uint)));
    }

    bool Image::isColorPlane(uint32_t plane) const
    {
        return (plane == 0 && numPlanes == 1 && !Formats::isDepthStencilOnly(createInfo.format));
    }

    // Initializes Image object and subresource metadata using AddressManager
    bool Image::init(const AddressManager &addressManager, const ImageCreateInfo &info)
    {
        if (info.mipLevels == 0 || info.mipLevels > maxImageMipLevels ||
            info.arraySize == 0 || info.extent.width == 0 || info.extent.height == 0)
        {
            fprintf(stderr, "[Image] invalid create info (dims=%ux%ux%u, mips=%u, slices=%u)\n",
                    info.extent.width, info.extent.height, info.extent.depth,
                    info.mipLevels, info.arraySize);
            return false;
        }

        destroy();

        createInfo = info;
        numPlanes = Formats::getPlaneCount(info.format);
        numSubresources = numPlanes * info.mipLevels * info.arraySize;

        subresourceInfoList = new SubresourceInfo[numSubresources]();
        tileInfoStride = addressManager.getTileInfoStride();
        tileInfoList = new uint8_t[numSubresources * tileInfoStride]();

        // Populate initial base subresource descriptors across all planes, mips, and array slices
        for (uint32_t plane = 0; plane < numPlanes; ++plane)
        {
            ChannelNumberFormat planeFormat = ChannelNumberFormat::Undefined;
            determineFormatForPlane(&planeFormat, plane);

            uint32_t mipWidth = info.extent.width;
            uint32_t mipHeight = info.extent.height;
            uint32_t mipDepth = info.extent.depth;

            for (uint32_t mip = 0; mip < info.mipLevels; ++mip)
            {
                for (uint32_t slice = 0; slice < info.arraySize; ++slice)
                {
                    const SubresourceId subresource = {plane, mip, slice};
                    const uint32_t index = calculateSubresourceId(subresource);
                    SubresourceInfo &subresourceInfo = subresourceInfoList[index];

                    subresourceInfo.subresourceId = subresource;
                    subresourceInfo.format = planeFormat;
                    subresourceInfo.extentTexels.width = std::max(1u, mipWidth);
                    subresourceInfo.extentTexels.height = std::max(1u, mipHeight);
                    subresourceInfo.extentTexels.depth = std::max(1u, mipDepth);
                    subresourceInfo.bitsPerTexel = Formats::getBitsPerPixel(planeFormat);
                }

                mipWidth = std::max(1u, mipWidth >> 1);
                mipHeight = std::max(1u, mipHeight >> 1);
                mipDepth = std::max(1u, mipDepth >> 1);
            }
        }

        // Call AddressManager2 to compute all hardware layout parameters, padding, and offsets
        if (!addressManager.initializeSubresourcesForImage(this, &gpuMemorySize, &gpuMemoryAlignment, &memoryLayout,
                                                           subresourceInfoList, reinterpret_cast<TileInfo *>(tileInfoList)))
        {
            fprintf(stderr, "[Image] AddressManager::initializeSubresourcesForImage failed\n");
            destroy();
            return false;
        }

        return true;
    }

    void Image::bindMemory(Buffer *bufferObject, uint64_t offset)
    {
        buffer = bufferObject;
        bindOffset = offset;
    }

    bool Image::createAndBind(Device &device, const AddressManager &addressManager,
                              const ImageCreateInfo &info, BufferDomain domain)
    {
        if (!init(addressManager, info))
            return false;

        ownBuffer = true;
        buffer = new Buffer();
        buffer->init(&device);

        const uint32_t alignBytes = static_cast<uint32_t>(
            std::min(gpuMemoryAlignment, static_cast<uint64_t>(UINT32_MAX)));

        if (!buffer->allocate(gpuMemorySize, alignBytes, domain, BufferAccessFlags::NoCpuAccess))
        {
            fprintf(stderr, "[Image] Buffer::allocate failed (size=%llu align=%u)\n",
                    (unsigned long long)gpuMemorySize, alignBytes);
            delete buffer;
            buffer = nullptr;
            ownBuffer = false;
            return false;
        }

        bindOffset = 0;
        return true;
    }

    void Image::destroy()
    {
        if (ownBuffer && buffer != nullptr)
        {
            buffer->destroy();
            delete buffer;
        }
        buffer = nullptr;
        ownBuffer = false;

        delete[] subresourceInfoList;
        delete[] tileInfoList;
        subresourceInfoList = nullptr;
        tileInfoList = nullptr;
        tileInfoStride = 0;

        numPlanes = 1;
        numSubresources = 0;
        gpuMemorySize = 0;
        gpuMemoryAlignment = 0;
    }

    const SubresourceInfo *Image::getSubresourceInfo(const SubresourceId &subresource) const
    {
        const uint32_t index = calculateSubresourceId(subresource);
        if (index >= numSubresources)
            return nullptr;
        return &subresourceInfoList[index];
    }

    const SubresourceInfo *Image::getSubresourceInfo(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const
    {
        return getSubresourceInfo(SubresourceId{plane, mipLevel, arraySlice});
    }

    const SubresourceInfo *Image::getSubresourceInfoByIndex(uint32_t index) const
    {
        if (index >= numSubresources)
            return nullptr;
        return &subresourceInfoList[index];
    }

    const TileInfo *Image::getTileInfo(const SubresourceId &subresource) const
    {
        return reinterpret_cast<const TileInfo *>(getTileInfoRaw(subresource.plane, subresource.mipLevel, subresource.arraySlice));
    }

    const TileInfo *Image::getTileInfo(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const
    {
        return getTileInfo(SubresourceId{plane, mipLevel, arraySlice});
    }

    void *Image::getTileInfoRaw(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const
    {
        return getTileInfoRawByIndex(calculateSubresourceId(SubresourceId{plane, mipLevel, arraySlice}));
    }

    void *Image::getTileInfoRawByIndex(uint32_t index) const
    {
        if (index >= numSubresources)
            return nullptr;
        return tileInfoList + (index * tileInfoStride);
    }

    SubresourceLayout Image::getSubresourceLayout(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const
    {
        const SubresourceInfo *subresourceInfo = getSubresourceInfo(plane, mipLevel, arraySlice);
        SubresourceLayout layout = {};
        if (subresourceInfo != nullptr)
        {
            layout.offset = bindOffset + subresourceInfo->offset;
            layout.size = subresourceInfo->size;
            layout.rowPitch = subresourceInfo->rowPitch;
            layout.depthPitch = subresourceInfo->depthPitch;
            layout.paddedWidth = subresourceInfo->actualExtentElements.width;
            layout.paddedHeight = subresourceInfo->actualExtentElements.height;
        }
        return layout;
    }

    uint64_t Image::getSubresourceBaseAddress(uint32_t plane, uint32_t mipLevel, uint32_t arraySlice) const
    {
        const SubresourceInfo *subresourceInfo = getSubresourceInfo(plane, mipLevel, arraySlice);
        if (subresourceInfo == nullptr)
            return 0;
        return subresourceInfo->offset;
    }

}