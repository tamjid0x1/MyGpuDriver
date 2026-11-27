#pragma once
#include <cstdlib>
#include <cstring>
#include <utility>
#include <new>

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
        if (buffer)
        {
            for (size_t i = 0; i < size; i++)
            {
                buffer[i].~T();
            }
            free(buffer);
            buffer = nullptr;
        }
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
            new (&buffer[size]) T(element);
            size++;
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

        for (size_t i = 0; i < size; i++)
        {
            new (&newBuffer[i]) T(std::move(buffer[i]));
            buffer[i].~T();
        }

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

    const T *getBuffer() const
    {
        return buffer;
    }

    T &operator[](size_t index)
    {
        return buffer[index];
    }

    const T &operator[](size_t index) const
    {
        return buffer[index];
    }

private:
    T *buffer = nullptr;
    size_t size = 0;
    size_t capacity = 0;
};