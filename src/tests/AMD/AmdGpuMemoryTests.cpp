#include "tests/AMD/AmdGpuMemoryTests.hpp"
#include "AMD/AmdGpuMemory.hpp"
#include <cstdio>
#include <unistd.h>

namespace GPU::Amd::Tests
{
    static bool testBufferAllocationAndCpuAccess(Device &device)
    {
        printf("  [TEST] Buffer Allocation & CPU Map/Unmap: ");

        Buffer buffer;
        buffer.init(&device);

        if (!buffer.allocate(4096, 4096, BufferDomain::Gtt,
                             static_cast<BufferAccessFlags>(BufferAccessFlags::CpuAccessRequired |
                                                            BufferAccessFlags::CpuUncachedSpeculativeWriteCombining)))
        {
            printf("FAILED (allocate failed)\n");
            return false;
        }

        if (buffer.getSize() != 4096)
        {
            printf("FAILED (size mismatch)\n");
            buffer.destroy();
            return false;
        }

        uint32_t *ptr = static_cast<uint32_t *>(buffer.map());
        if (!ptr)
        {
            printf("FAILED (map returned nullptr)\n");
            buffer.destroy();
            return false;
        }

        ptr[0] = 0x12345678;
        ptr[1023] = 0x87654321;

        if (ptr[0] != 0x12345678 || ptr[1023] != 0x87654321)
        {
            printf("FAILED (readback mismatch)\n");
            buffer.unmap();
            buffer.destroy();
            return false;
        }

        if (!buffer.unmap())
        {
            printf("FAILED (unmap failed)\n");
            buffer.destroy();
            return false;
        }

        if (!buffer.destroy())
        {
            printf("FAILED (destroy failed)\n");
            return false;
        }

        printf("PASSED\n");
        return true;
    }

    static bool testBufferWaitForIdle(Device &device)
    {
        printf("  [TEST] Buffer waitForIdle: ");

        Buffer buffer;
        buffer.init(&device);

        if (!buffer.allocate(4096, 4096, BufferDomain::Gtt, BufferAccessFlags::CpuAccessRequired))
        {
            printf("FAILED (allocate failed)\n");
            return false;
        }

        bool busy = true;
        if (!buffer.waitForIdle(1000000000ULL, busy))
        {
            printf("FAILED (waitForIdle failed)\n");
            buffer.destroy();
            return false;
        }

        if (busy)
        {
            printf("FAILED (idle buffer reported busy)\n");
            buffer.destroy();
            return false;
        }

        buffer.destroy();
        printf("PASSED\n");
        return true;
    }

    static bool testBufferQueryInfo(Device &device)
    {
        printf("  [TEST] Buffer queryInfo: ");

        Buffer buffer;
        buffer.init(&device);

        if (!buffer.allocate(8192, 4096, BufferDomain::Gtt, BufferAccessFlags::CpuAccessRequired))
        {
            printf("FAILED (allocate failed)\n");
            return false;
        }

        BufferInfo info = {};
        if (!buffer.queryInfo(info))
        {
            printf("FAILED (queryInfo failed)\n");
            buffer.destroy();
            return false;
        }

        if (info.allocationSizeBytes < 8192)
        {
            printf("FAILED (reported size %llu < 8192)\n", (unsigned long long)info.allocationSizeBytes);
            buffer.destroy();
            return false;
        }

        buffer.destroy();
        printf("PASSED (size=%llu bytes, align=%llu bytes)\n",
               (unsigned long long)info.allocationSizeBytes,
               (unsigned long long)info.physicalAlignmentBytes);
        return true;
    }

    static bool testBufferExportImport(Device &device)
    {
        printf("  [TEST] Buffer Export & Import (DMA-BUF): ");

        Buffer originalBuffer;
        originalBuffer.init(&device);

        if (!originalBuffer.allocate(4096, 4096, BufferDomain::Gtt, BufferAccessFlags::CpuAccessRequired))
        {
            printf("FAILED (allocate original failed)\n");
            return false;
        }

        uint32_t sharedHandle = 0;
        if (!originalBuffer.exportBuffer(SharedHandleType::DmaBufFileDescriptor, sharedHandle))
        {
            printf("FAILED (exportBuffer failed)\n");
            originalBuffer.destroy();
            return false;
        }

        Buffer importedBuffer;
        importedBuffer.init(&device);
        if (!importedBuffer.importBuffer(SharedHandleType::DmaBufFileDescriptor, sharedHandle))
        {
            printf("FAILED (importBuffer failed)\n");
            close(sharedHandle);
            originalBuffer.destroy();
            return false;
        }

        if (importedBuffer.getSize() < 4096)
        {
            printf("FAILED (imported size mismatch: %llu)\n", (unsigned long long)importedBuffer.getSize());
            importedBuffer.destroy();
            originalBuffer.destroy();
            return false;
        }

        importedBuffer.destroy();
        originalBuffer.destroy();
        close(sharedHandle);

        printf("PASSED (dma-buf fd successfully exported & imported)\n");
        return true;
    }

    static bool testVirtualAddressSpaceMapUnmap(Device &device)
    {
        printf("  [TEST] VirtualAddressSpace allocateRange, map, unmap, freeRange: ");

        Buffer buffer;
        buffer.init(&device);

        if (!buffer.allocate(4096, 4096, BufferDomain::Gtt, BufferAccessFlags::CpuAccessRequired))
        {
            printf("FAILED (allocate buffer failed)\n");
            return false;
        }

        uint64_t virtualAddress = 0;
        VirtualAddressRangeHandle vaRangeHandle;

        if (!VirtualAddressSpace::allocateRange(device, 4096, 4096, 0,
                                               VirtualAddressRange::None,
                                               virtualAddress, vaRangeHandle))
        {
            printf("FAILED (allocateRange failed)\n");
            buffer.destroy();
            return false;
        }

        if (virtualAddress == 0 || !vaRangeHandle.isValid())
        {
            printf("FAILED (invalid VA or handle)\n");
            VirtualAddressSpace::freeRange(vaRangeHandle);
            buffer.destroy();
            return false;
        }

        if (!VirtualAddressSpace::map(device, buffer.getHandle(), 0, 4096, virtualAddress,
                                      static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable),
                                      MemoryType::Default))
        {
            printf("FAILED (map failed)\n");
            VirtualAddressSpace::freeRange(vaRangeHandle);
            buffer.destroy();
            return false;
        }

        if (!VirtualAddressSpace::unmap(device, buffer.getHandle(), 0, 4096, virtualAddress))
        {
            printf("FAILED (unmap failed)\n");
            VirtualAddressSpace::freeRange(vaRangeHandle);
            buffer.destroy();
            return false;
        }

        if (!VirtualAddressSpace::freeRange(vaRangeHandle))
        {
            printf("FAILED (freeRange failed)\n");
            buffer.destroy();
            return false;
        }

        buffer.destroy();
        printf("PASSED (VA=0x%llx)\n", (unsigned long long)virtualAddress);
        return true;
    }

    static bool testVirtualAddressSpacePrt(Device &device)
    {
        printf("  [TEST] VirtualAddressSpace PRT (reservePrt, replacePrt, discardPrt): ");

        uint64_t virtualAddress = 0;
        VirtualAddressRangeHandle prtVaRangeHandle;
        constexpr uint64_t prtSize = 64 * 1024;

        if (!VirtualAddressSpace::allocateRange(device, prtSize, 4096, 0,
                                               VirtualAddressRange::None,
                                               virtualAddress, prtVaRangeHandle))
        {
            printf("FAILED (allocateRange for PRT failed)\n");
            return false;
        }

        if (!VirtualAddressSpace::reservePrt(device, prtSize, virtualAddress, MemoryType::Default))
        {
            printf("FAILED (reservePrt failed)\n");
            VirtualAddressSpace::freeRange(prtVaRangeHandle);
            return false;
        }

        Buffer tileBuffer;
        tileBuffer.init(&device);
        if (!tileBuffer.allocate(4096, 4096, BufferDomain::Gtt, BufferAccessFlags::CpuAccessRequired))
        {
            printf("FAILED (tile allocate failed)\n");
            VirtualAddressSpace::discardPrt(device, prtSize, virtualAddress);
            VirtualAddressSpace::freeRange(prtVaRangeHandle);
            return false;
        }

        if (!VirtualAddressSpace::replacePrt(device, tileBuffer.getHandle(), 0, 4096,
                                            virtualAddress + 4096,
                                            static_cast<BufferMapFlags>(BufferMapFlags::MapReadable | BufferMapFlags::MapWritable),
                                            MemoryType::Default))
        {
            printf("FAILED (replacePrt bind failed)\n");
            tileBuffer.destroy();
            VirtualAddressSpace::discardPrt(device, prtSize, virtualAddress);
            VirtualAddressSpace::freeRange(prtVaRangeHandle);
            return false;
        }

        BufferObjectHandle nullBoHandle = {};
        if (!VirtualAddressSpace::replacePrt(device, nullBoHandle, 0, 4096,
                                            virtualAddress + 4096,
                                            BufferMapFlags::MapReadable,
                                            MemoryType::Default))
        {
            printf("FAILED (replacePrt unbind back to PRT failed)\n");
            tileBuffer.destroy();
            VirtualAddressSpace::discardPrt(device, prtSize, virtualAddress);
            VirtualAddressSpace::freeRange(prtVaRangeHandle);
            return false;
        }

        if (!VirtualAddressSpace::discardPrt(device, prtSize, virtualAddress))
        {
            printf("FAILED (discardPrt failed)\n");
            tileBuffer.destroy();
            VirtualAddressSpace::freeRange(prtVaRangeHandle);
            return false;
        }

        tileBuffer.destroy();
        VirtualAddressSpace::freeRange(prtVaRangeHandle);

        printf("PASSED\n");
        return true;
    }

    bool runAllMemoryTests(Device &device)
    {
        printf("Running memory tests\n");

        bool allPassed = true;

        if (!testBufferAllocationAndCpuAccess(device))
            allPassed = false;

        if (!testBufferWaitForIdle(device))
            allPassed = false;

        if (!testBufferQueryInfo(device))
            allPassed = false;

        if (!testBufferExportImport(device))
            allPassed = false;

        if (!testVirtualAddressSpaceMapUnmap(device))
            allPassed = false;

        if (!testVirtualAddressSpacePrt(device))
            allPassed = false;

        if (allPassed)
        {
            printf("All memory teststs pased\n");
        }
        else
        {
            printf("Some memory tests failed\n");
        }

        return allPassed;
    }
}
