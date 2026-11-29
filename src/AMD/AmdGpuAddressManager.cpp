#include "AMD/AmdGpuAddressManager.hpp"
#include "AMD/AmdGpuImage.hpp"
#include "core/addrlib.h"

#include <cstdio>
#include <cstdlib>

namespace GPU::Amd
{
    void *ADDR_API AddressManager::allocateSystemMemory(const ADDR_ALLOCSYSMEM_INPUT *input)
    {
        return malloc(input->sizeInBytes);
    }

    ADDR_E_RETURNCODE ADDR_API AddressManager::freeSystemMemory(const ADDR_FREESYSMEM_INPUT *input)
    {
        free(input->pVirtAddr);
        return ADDR_OK;
    }

    AddressManager *AddressManager::create(const Info &info)
    {
        const uint32_t graphicsMajor = (info.graphicsIpInfo.level.major > 0) ? info.graphicsIpInfo.level.major : 9;
        // AddressManager1 handles Graphics 6 through Graphics 8; AddressManager2 handles Graphics 9 and newer.
        AddressManager *manager = nullptr;
        if (graphicsMajor < 9)
        {
            manager = new AddressManager1();
        }
        else
        {
            manager = new AddressManager2();
        }
        manager->graphicsIpMajor = graphicsMajor;
        return manager;
    }

    bool AddressManager::init(const Info &info)
    {
        ADDR_CREATE_INPUT createInput = {};
        ADDR_CREATE_OUTPUT createOutput = {};
        createInput.size = sizeof(ADDR_CREATE_INPUT);
        createOutput.size = sizeof(ADDR_CREATE_OUTPUT);

        this->info = info;
        graphicsIpMajor = (info.graphicsIpInfo.level.major > 0) ? info.graphicsIpInfo.level.major : 9;

        // Graphics 6 through Graphics 8 use SOUTHERNISLAND; Graphics 9 and newer use ARCTICISLAND.
        if (graphicsIpMajor <= 8)
        {
            createInput.chipEngine = CIASICIDGFXENGINE_SOUTHERNISLAND;
        }
        else
        {
            createInput.chipEngine = CIASICIDGFXENGINE_ARCTICISLAND;
        }

        createInput.chipFamily = info.family;
        createInput.chipRevision = info.chipRevision;

        createInput.regValue.gbAddrConfig = info.gbAddrConfig;

        // Graphics 6 through Graphics 8 require tile mode tables and memory configuration registers.
        if (graphicsIpMajor <= 8)
        {
            createInput.createFlags.useTileIndex = 1;
            createInput.createFlags.checkLast2DLevel = (graphicsIpMajor == 6);

            createInput.regValue.backendDisables = info.backendDisableMask;
            createInput.regValue.noOfBanks = (info.mcArbRamcfg >> 0) & 0x3;
            createInput.regValue.noOfRanks = (info.mcArbRamcfg >> 2) & 0x1;
            createInput.regValue.pTileConfig = info.gbTileMode;
            createInput.regValue.noOfEntries =
                static_cast<uint32_t>(sizeof(info.gbTileMode) / sizeof(info.gbTileMode[0]));
            createInput.regValue.pMacroTileConfig = info.gbMacroTileMode;
            createInput.regValue.noOfMacroEntries =
                static_cast<uint32_t>(sizeof(info.gbMacroTileMode) / sizeof(info.gbMacroTileMode[0]));
        }

        createInput.createFlags.nonPower2MemConfig =
            (info.vramBitWidth > 0 && ((info.vramBitWidth & (info.vramBitWidth - 1)) != 0));

        createInput.minPitchAlignPixels = 1;
        createInput.hClient = this;
        createInput.callbacks.allocSysMem = allocateSystemMemory;
        createInput.callbacks.freeSysMem = freeSystemMemory;

        ADDR_E_RETURNCODE result = AddrCreate(&createInput, &createOutput);
        if (result != ADDR_OK)
        {
            fprintf(
                stderr,
                "[AddressManager] AddrCreate failed with error %d (engine=0x%X, family=%u, rev=%u)\n",
                result,
                createInput.chipEngine,
                createInput.chipFamily,
                createInput.chipRevision);
            return false;
        }

        addressLibraryHandle = createOutput.hLib;
        return true;
    }

    void AddressManager::destroy()
    {
        if (addressLibraryHandle != nullptr)
        {
            AddrDestroy(addressLibraryHandle);
            addressLibraryHandle = nullptr;
        }
    }
}