#pragma once
#include <cstddef>
#include <cstdlib>
#include <cstring>

class String
{
public:
    String() = default;

    String(const char *str)
    {
        assign(str);
    }

    ~String()
    {
        destroy();
    }

    String(const String &other)
    {
        assign(other.c_str());
    }

    String &operator=(const String &other)
    {
        if (this != &other)
        {
            assign(other.c_str());
        }
        return *this;
    }

    String(String &&other) noexcept
        : m_buffer(other.m_buffer), m_length(other.m_length)
    {
        other.m_buffer = nullptr;
        other.m_length = 0;
    }

    String &operator=(String &&other) noexcept
    {
        if (this != &other)
        {
            destroy();
            m_buffer = other.m_buffer;
            m_length = other.m_length;
            other.m_buffer = nullptr;
            other.m_length = 0;
        }
        return *this;
    }

    bool assign(const char *str)
    {
        destroy();
        if (str == nullptr)
        {
            return true;
        }

        m_length = strlen(str);
        m_buffer = static_cast<char *>(malloc(m_length + 1));
        if (!m_buffer)
        {
            m_length = 0;
            return false;
        }

        memcpy(m_buffer, str, m_length + 1);
        return true;
    }

    void destroy()
    {
        if (m_buffer)
        {
            free(m_buffer);
            m_buffer = nullptr;
        }
        m_length = 0;
    }

    const char *c_str() const
    {
        return m_buffer ? m_buffer : "";
    }

    size_t length() const
    {
        return m_length;
    }

    bool isEmpty() const
    {
        return m_length == 0;
    }

    bool operator==(const String &other) const
    {
        if (m_length != other.m_length) return false;
        if (m_length == 0) return true;
        return strcmp(c_str(), other.c_str()) == 0;
    }

    bool operator==(const char *other) const
    {
        if (!other) return isEmpty();
        return strcmp(c_str(), other) == 0;
    }

private:
    char *m_buffer = nullptr;
    size_t m_length = 0;
};
