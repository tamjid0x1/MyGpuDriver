#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <type_traits>
#include <utility>

template <typename T>
struct DefaultHash
{
    uint64_t operator()(const T &key) const
    {
        if constexpr (std::is_pointer_v<T>)
        {
            uintptr_t val = reinterpret_cast<uintptr_t>(key);
            val ^= val >> 30;
            val *= 0xbf58476d1ce4e5b9ULL;
            val ^= val >> 27;
            val *= 0x94d049bb133111ebULL;
            val ^= val >> 31;
            return val;
        }
        else if constexpr (std::is_integral_v<T>)
        {
            uint64_t val = static_cast<uint64_t>(key);
            val ^= val >> 30;
            val *= 0xbf58476d1ce4e5b9ULL;
            val ^= val >> 27;
            val *= 0x94d049bb133111ebULL;
            val ^= val >> 31;
            return val;
        }
        else
        {
            return static_cast<uint64_t>(key);
        }
    }
};

template <typename T>
struct DefaultEqual
{
    bool operator()(const T &a, const T &b) const
    {
        return a == b;
    }
};

template <typename Key, typename Value, typename Hash = DefaultHash<Key>, typename KeyEqual = DefaultEqual<Key>>
class HashMap
{
public:
    enum class EntryState : uint8_t
    {
        Empty,
        Occupied,
        Deleted
    };

    struct Entry
    {
        Key key;
        Value value;
        EntryState state = EntryState::Empty;
    };

    struct KeyValuePair
    {
        const Key &key;
        Value &value;
    };

    struct ConstKeyValuePair
    {
        const Key &key;
        const Value &value;
    };

    class Iterator
    {
    public:
        Iterator(Entry *current, Entry *end) : current(current), end(end)
        {
            advanceToValid();
        }

        KeyValuePair operator*() const
        {
            return KeyValuePair{current->key, current->value};
        }

        Iterator &operator++()
        {
            if (current != end)
            {
                current++;
                advanceToValid();
            }
            return *this;
        }

        bool operator!=(const Iterator &other) const
        {
            return current != other.current;
        }

        bool operator==(const Iterator &other) const
        {
            return current == other.current;
        }

    private:
        void advanceToValid()
        {
            while (current != end && current->state != EntryState::Occupied)
            {
                current++;
            }
        }

        Entry *current = nullptr;
        Entry *end = nullptr;
    };

    class ConstIterator
    {
    public:
        ConstIterator(const Entry *current, const Entry *end) : current(current), end(end)
        {
            advanceToValid();
        }

        ConstKeyValuePair operator*() const
        {
            return ConstKeyValuePair{current->key, current->value};
        }

        ConstIterator &operator++()
        {
            if (current != end)
            {
                current++;
                advanceToValid();
            }
            return *this;
        }

        bool operator!=(const ConstIterator &other) const
        {
            return current != other.current;
        }

        bool operator==(const ConstIterator &other) const
        {
            return current == other.current;
        }

    private:
        void advanceToValid()
        {
            while (current != end && current->state != EntryState::Occupied)
            {
                current++;
            }
        }

        const Entry *current = nullptr;
        const Entry *end = nullptr;
    };

    HashMap() = default;

    ~HashMap()
    {
        destroy();
    }

    HashMap(const HashMap &) = delete;
    HashMap &operator=(const HashMap &) = delete;

    HashMap(HashMap &&other) noexcept
    {
        entries = other.entries;
        capacity = other.capacity;
        size = other.size;
        tombstoneCount = other.tombstoneCount;

        other.entries = nullptr;
        other.capacity = 0;
        other.size = 0;
        other.tombstoneCount = 0;
    }

    HashMap &operator=(HashMap &&other) noexcept
    {
        if (this != &other)
        {
            destroy();

            entries = other.entries;
            capacity = other.capacity;
            size = other.size;
            tombstoneCount = other.tombstoneCount;

            other.entries = nullptr;
            other.capacity = 0;
            other.size = 0;
            other.tombstoneCount = 0;
        }
        return *this;
    }

    bool init(size_t initialCapacity = 16)
    {
        destroy();

        size_t cap = 16;
        while (cap < initialCapacity)
        {
            cap <<= 1;
        }

        entries = (Entry *)malloc(sizeof(Entry) * cap);
        if (!entries)
        {
            return false;
        }

        for (size_t i = 0; i < cap; i++)
        {
            entries[i].state = EntryState::Empty;
        }

        capacity = cap;
        size = 0;
        tombstoneCount = 0;
        return true;
    }

    void destroy()
    {
        if (entries)
        {
            for (size_t i = 0; i < capacity; i++)
            {
                if (entries[i].state == EntryState::Occupied)
                {
                    entries[i].key.~Key();
                    entries[i].value.~Value();
                }
            }
            free(entries);
            entries = nullptr;
        }
        capacity = 0;
        size = 0;
        tombstoneCount = 0;
    }

    void clear()
    {
        if (!entries)
        {
            return;
        }

        for (size_t i = 0; i < capacity; i++)
        {
            if (entries[i].state == EntryState::Occupied)
            {
                entries[i].key.~Key();
                entries[i].value.~Value();
            }
            entries[i].state = EntryState::Empty;
        }

        size = 0;
        tombstoneCount = 0;
    }

    bool findAllocate(const Key &key, bool &alreadyExists, Value **outValue)
    {
        if (!entries)
        {
            if (!init(16))
            {
                return false;
            }
        }

        // Rehash if load factor (including tombstones) exceeds 70%
        if ((size + tombstoneCount + 1) * 10 >= capacity * 7)
        {
            if (!rehash(capacity * 2))
            {
                return false;
            }
        }

        const size_t mask = capacity - 1;
        size_t idx = hashFunc(key) & mask;
        int64_t firstDeletedSlot = -1;

        for (size_t step = 0; step < capacity; step++)
        {
            size_t slot = (idx + step) & mask;
            if (entries[slot].state == EntryState::Occupied)
            {
                if (keyEqual(entries[slot].key, key))
                {
                    alreadyExists = true;
                    if (outValue)
                    {
                        *outValue = &entries[slot].value;
                    }
                    return true;
                }
            }
            else if (entries[slot].state == EntryState::Deleted)
            {
                if (firstDeletedSlot < 0)
                {
                    firstDeletedSlot = static_cast<int64_t>(slot);
                }
            }
            else
            {
                // Reached an Empty slot, key does not exist
                size_t targetSlot = (firstDeletedSlot >= 0) ? static_cast<size_t>(firstDeletedSlot) : slot;

                if (entries[targetSlot].state == EntryState::Deleted)
                {
                    tombstoneCount--;
                }

                new (&entries[targetSlot].key) Key(key);
                new (&entries[targetSlot].value) Value();
                entries[targetSlot].state = EntryState::Occupied;
                size++;

                alreadyExists = false;
                if (outValue)
                {
                    *outValue = &entries[targetSlot].value;
                }
                return true;
            }
        }

        // If table was full of tombstones and key not found, use firstDeletedSlot
        if (firstDeletedSlot >= 0)
        {
            size_t targetSlot = static_cast<size_t>(firstDeletedSlot);
            tombstoneCount--;

            new (&entries[targetSlot].key) Key(key);
            new (&entries[targetSlot].value) Value();
            entries[targetSlot].state = EntryState::Occupied;
            size++;

            alreadyExists = false;
            if (outValue)
            {
                *outValue = &entries[targetSlot].value;
            }
            return true;
        }

        return false;
    }

    bool insert(const Key &key, const Value &value)
    {
        bool alreadyExists = false;
        Value *valPtr = nullptr;
        if (!findAllocate(key, alreadyExists, &valPtr))
        {
            return false;
        }

        *valPtr = value;
        return true;
    }

    Value *find(const Key &key)
    {
        if (!entries || size == 0)
        {
            return nullptr;
        }

        const size_t mask = capacity - 1;
        size_t idx = hashFunc(key) & mask;

        for (size_t step = 0; step < capacity; step++)
        {
            size_t slot = (idx + step) & mask;
            if (entries[slot].state == EntryState::Occupied)
            {
                if (keyEqual(entries[slot].key, key))
                {
                    return &entries[slot].value;
                }
            }
            else if (entries[slot].state == EntryState::Empty)
            {
                return nullptr;
            }
        }

        return nullptr;
    }

    const Value *find(const Key &key) const
    {
        if (!entries || size == 0)
        {
            return nullptr;
        }

        const size_t mask = capacity - 1;
        size_t idx = hashFunc(key) & mask;

        for (size_t step = 0; step < capacity; step++)
        {
            size_t slot = (idx + step) & mask;
            if (entries[slot].state == EntryState::Occupied)
            {
                if (keyEqual(entries[slot].key, key))
                {
                    return &entries[slot].value;
                }
            }
            else if (entries[slot].state == EntryState::Empty)
            {
                return nullptr;
            }
        }

        return nullptr;
    }

    bool contains(const Key &key) const
    {
        return find(key) != nullptr;
    }

    bool erase(const Key &key)
    {
        if (!entries || size == 0)
        {
            return false;
        }

        const size_t mask = capacity - 1;
        size_t idx = hashFunc(key) & mask;

        for (size_t step = 0; step < capacity; step++)
        {
            size_t slot = (idx + step) & mask;
            if (entries[slot].state == EntryState::Occupied)
            {
                if (keyEqual(entries[slot].key, key))
                {
                    entries[slot].key.~Key();
                    entries[slot].value.~Value();
                    entries[slot].state = EntryState::Deleted;
                    size--;
                    tombstoneCount++;
                    return true;
                }
            }
            else if (entries[slot].state == EntryState::Empty)
            {
                return false;
            }
        }

        return false;
    }

    size_t getSize() const
    {
        return size;
    }

    size_t getCapacity() const
    {
        return capacity;
    }

    Iterator begin()
    {
        return Iterator(entries, entries + capacity);
    }

    Iterator end()
    {
        return Iterator(entries + capacity, entries + capacity);
    }

    ConstIterator begin() const
    {
        return ConstIterator(entries, entries + capacity);
    }

    ConstIterator end() const
    {
        return ConstIterator(entries + capacity, entries + capacity);
    }

private:
    bool rehash(size_t newCapacity)
    {
        Entry *oldEntries = entries;
        size_t oldCapacity = capacity;

        Entry *newEntries = (Entry *)malloc(sizeof(Entry) * newCapacity);
        if (!newEntries)
        {
            return false;
        }

        for (size_t i = 0; i < newCapacity; i++)
        {
            newEntries[i].state = EntryState::Empty;
        }

        entries = newEntries;
        capacity = newCapacity;
        size = 0;
        tombstoneCount = 0;

        const size_t mask = newCapacity - 1;
        for (size_t i = 0; i < oldCapacity; i++)
        {
            if (oldEntries[i].state == EntryState::Occupied)
            {
                size_t idx = hashFunc(oldEntries[i].key) & mask;
                for (size_t step = 0; step < newCapacity; step++)
                {
                    size_t slot = (idx + step) & mask;
                    if (entries[slot].state == EntryState::Empty)
                    {
                        new (&entries[slot].key) Key(std::move(oldEntries[i].key));
                        new (&entries[slot].value) Value(std::move(oldEntries[i].value));
                        entries[slot].state = EntryState::Occupied;
                        size++;
                        break;
                    }
                }
                oldEntries[i].key.~Key();
                oldEntries[i].value.~Value();
            }
        }

        free(oldEntries);
        return true;
    }

    Entry *entries = nullptr;
    size_t capacity = 0;
    size_t size = 0;
    size_t tombstoneCount = 0;
    Hash hashFunc{};
    KeyEqual keyEqual{};
};
