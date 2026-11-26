#pragma once
#include <cstdlib>
#include <cstring>

template <typename T>
class Vector
{
public:
    bool init(size_t reserveCapacity = 8)
    {
        return reserve(reserveCapacity);
    }

    void destroy()
    {
        free(buffer);
        buffer = nullptr;
        size = 0;
        capacity = 0;
    }

    bool pushBack(const T &element)
    {
        bool ok = true;
        if (size == capacity)
        {
            size_t newCapacity = capacity < 8 ? 8 : capacity * 2;
            ok = reserve(newCapacity);
        }
        if (ok)
        {
            buffer[size++] = element;
        }
        return ok;
    }

    bool reserve(size_t newCapacity)
    {
        if (newCapacity <= capacity)
        {
            return true;
        }
        T *newBuffer = (T *)malloc(sizeof(T) * newCapacity);
        if (!newBuffer)
        {
            return false;
        }

        memcpy(newBuffer, buffer, sizeof(T) * size);

        if (buffer)
        {
            free(buffer);
        }

        buffer = newBuffer;
        capacity = newCapacity;
        return true;
    }

    size_t getSize() const
    {
        return size;
    }

    size_t getCapacity() const
    {
        return capacity;
    }

    T *getBuffer()
    {
        return buffer;
    }

    T &operator[](size_t index)
    {
        return buffer[index];
    }

private:
    T *buffer = nullptr;
    size_t size = 0;
    size_t capacity = 0;
};