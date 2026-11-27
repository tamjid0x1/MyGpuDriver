#include "tests/HashMapTests.hpp"
#include "HashMap.hpp"
#include <cstdio>
#include <cstdint>

namespace Tests
{
    static bool testHashMapBasic()
    {
        printf("Test: HashMap Basic Operations\n");

        HashMap<uint32_t, uint32_t> map;
        if (!map.init(16))
        {
            printf("FAIL: Failed to init map\n");
            return false;
        }

        if (map.getSize() != 0)
        {
            printf("FAIL: Initial size should be 0\n");
            return false;
        }

        map.insert(10, 100);
        map.insert(20, 200);
        map.insert(30, 300);

        if (map.getSize() != 3)
        {
            printf("FAIL: Expected size 3, got %zu\n", map.getSize());
            return false;
        }

        uint32_t *v10 = map.find(10);
        uint32_t *v20 = map.find(20);
        uint32_t *v30 = map.find(30);
        uint32_t *v99 = map.find(99);

        if (!v10 || *v10 != 100 || !v20 || *v20 != 200 || !v30 || *v30 != 300 || v99 != nullptr)
        {
            printf("FAIL: Value lookup mismatch\n");
            return false;
        }

        printf("PASS: HashMap basic operations successful\n");
        return true;
    }

    static bool testHashMapFindAllocate()
    {
        printf("Test: HashMap FindAllocate (PAL pattern)\n");

        HashMap<void *, uint32_t> map;
        if (!map.init(16))
        {
            printf("FAIL: Failed to init map\n");
            return false;
        }

        void *dummyPtr = reinterpret_cast<void *>(0x12345678ULL);

        bool alreadyExists = false;
        uint32_t *refCount = nullptr;

        // First allocation
        if (!map.findAllocate(dummyPtr, alreadyExists, &refCount) || alreadyExists || !refCount)
        {
            printf("FAIL: Expected new allocation on first call\n");
            return false;
        }

        *refCount = 1;

        // Second allocation (same pointer)
        if (!map.findAllocate(dummyPtr, alreadyExists, &refCount) || !alreadyExists || !refCount)
        {
            printf("FAIL: Expected alreadyExists on second call\n");
            return false;
        }

        if (*refCount != 1)
        {
            printf("FAIL: Expected refcount to be 1\n");
            return false;
        }

        (*refCount)++;

        // Third lookup
        uint32_t *lookup = map.find(dummyPtr);
        if (!lookup || *lookup != 2)
        {
            printf("FAIL: Expected refcount 2, got %u\n", lookup ? *lookup : 0);
            return false;
        }

        printf("PASS: HashMap findAllocate pattern successful\n");
        return true;
    }

    static bool testHashMapEraseAndTombstones()
    {
        printf("Test: HashMap Erase & Tombstones\n");

        HashMap<uint32_t, uint32_t> map;
        map.init(16);

        map.insert(1, 10);
        map.insert(2, 20);
        map.insert(3, 30);

        if (!map.erase(2))
        {
            printf("FAIL: Failed to erase key 2\n");
            return false;
        }

        if (map.contains(2))
        {
            printf("FAIL: Map still contains key 2 after erase\n");
            return false;
        }

        if (map.getSize() != 2)
        {
            printf("FAIL: Size should be 2 after erase\n");
            return false;
        }

        // Inserting back into tombstone slot
        map.insert(2, 200);
        uint32_t *val = map.find(2);
        if (!val || *val != 200)
        {
            printf("FAIL: Re-inserted key 2 has wrong value\n");
            return false;
        }

        printf("PASS: HashMap erase & tombstones successful\n");
        return true;
    }

    static bool testHashMapGrowthAndIteration()
    {
        printf("Test: HashMap Growth & Iteration\n");

        HashMap<uint32_t, uint32_t> map;
        map.init(16);

        for (uint32_t i = 0; i < 100; i++)
        {
            map.insert(i, i * 10);
        }

        if (map.getSize() != 100)
        {
            printf("FAIL: Expected size 100, got %zu\n", map.getSize());
            return false;
        }

        for (uint32_t i = 0; i < 100; i++)
        {
            uint32_t *val = map.find(i);
            if (!val || *val != i * 10)
            {
                printf("FAIL: Mismatch for key %u\n", i);
                return false;
            }
        }

        // Test range-for iteration
        size_t iteratedCount = 0;
        for (auto entry : map)
        {
            if (entry.value != entry.key * 10)
            {
                printf("FAIL: Iterated value mismatch for key %u\n", entry.key);
                return false;
            }
            iteratedCount++;
        }

        if (iteratedCount != 100)
        {
            printf("FAIL: Iteration count %zu does not match size 100\n", iteratedCount);
            return false;
        }

        printf("PASS: HashMap growth & iteration successful\n");
        return true;
    }

    void runAllHashMapTests()
    {
        printf("Running HashMap tests\n");

        uint32_t passed = 0;
        uint32_t total = 4;

        if (testHashMapBasic()) passed++;
        if (testHashMapFindAllocate()) passed++;
        if (testHashMapEraseAndTombstones()) passed++;
        if (testHashMapGrowthAndIteration()) passed++;

        printf("%u out of %u HashMap tests passed\n\n", passed, total);
    }
}
