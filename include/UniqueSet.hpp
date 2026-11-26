#pragma once
#include "SmallBuffer.hpp"
#include <cstddef>
#include <cstdint>

template <typename T, size_t InlineCapacity = 16>
class UniqueSet
{
public:
    bool insert(const T &element)
    {
        for (size_t i = 0; i < m_size; i++)
        {
            if (m_buffer[i] == element)
            {
                return true;
            }
        }

        if (m_size == m_buffer.getCapacity())
        {
            return false;
        }

        m_buffer[m_size++] = element;
        return true;
    }

    size_t getSize() const
    {
        return m_size;
    }

    T *data()
    {
        return m_buffer.data();
    }

    const T *data() const
    {
        return m_buffer.data();
    }

    T &operator[](size_t index)
    {
        return m_buffer[index];
    }

    const T &operator[](size_t index) const
    {
        return m_buffer[index];
    }

private:
    SmallBuffer<T, InlineCapacity> m_buffer;
    size_t m_size = 0;
};
