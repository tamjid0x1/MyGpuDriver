#pragma once
#include <cstddef>
#include <cstdint>

template <typename T, size_t InlineCapacity = 16>
class SmallBuffer
{
public:
    SmallBuffer(size_t capacity = InlineCapacity)
        : m_capacity(capacity)
    {
        if (capacity > InlineCapacity)
        {
            m_heapData = new T[capacity];
            m_data = m_heapData;
        }
        else
        {
            m_data = m_inlineData;
        }
    }

    ~SmallBuffer()
    {
        delete[] m_heapData;
    }

    SmallBuffer(const SmallBuffer &) = delete;
    SmallBuffer &operator=(const SmallBuffer &) = delete;

    SmallBuffer(SmallBuffer &&other) noexcept
        : m_capacity(other.m_capacity)
    {
        if (other.m_heapData)
        {
            m_heapData = other.m_heapData;
            m_data = m_heapData;
            other.m_heapData = nullptr;
            other.m_data = nullptr;
        }
        else
        {
            m_data = m_inlineData;
            for (size_t i = 0; i < other.m_capacity; i++)
            {
                m_inlineData[i] = other.m_inlineData[i];
            }
        }
    }

    T *data()
    {
        return m_data;
    }

    const T *data() const
    {
        return m_data;
    }

    size_t getCapacity() const
    {
        return m_capacity;
    }

    T &operator[](size_t index)
    {
        return m_data[index];
    }

    const T &operator[](size_t index) const
    {
        return m_data[index];
    }

private:
    size_t m_capacity = 0;
    T *m_data = nullptr;
    T *m_heapData = nullptr;
    T m_inlineData[InlineCapacity];
};
