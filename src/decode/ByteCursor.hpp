// SPDX-License-Identifier: GPL-3.0-or-later
// Bounds-checked readers over a file in memory: bytes in order, and bits within one record.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>
#include <vector>

namespace wxl_db2
{
    /// Reads plain values in file order; every read fails instead of running past the end.
    class ByteCursor
    {
    public:
        ByteCursor(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}

        template <class T>
        bool Read(T& value)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            if (m_pos > m_size || sizeof(T) > m_size - m_pos) return false;
            std::memcpy(&value, m_data + m_pos, sizeof(T));
            m_pos += sizeof(T);
            return true;
        }

        template <class T>
        bool ReadArray(std::vector<T>& out, size_t count)
        {
            if (count > (std::numeric_limits<size_t>::max)() / sizeof(T)) return false;
            const size_t bytes = count * sizeof(T);
            if (m_pos > m_size || bytes > m_size - m_pos) return false;
            out.resize(count);
            if (bytes) std::memcpy(out.data(), m_data + m_pos, bytes);
            m_pos += bytes;
            return true;
        }

        bool Seek(size_t pos)
        {
            if (pos > m_size) return false;
            m_pos = pos;
            return true;
        }

        bool Skip(size_t bytes) { return bytes <= m_size - std::min(m_pos, m_size) && Seek(m_pos + bytes); }

        size_t Position() const noexcept { return m_pos; }
        const uint8_t* Data() const noexcept { return m_data; }
        size_t Size() const noexcept { return m_size; }

    private:
        const uint8_t* m_data = nullptr;
        size_t m_size = 0;
        size_t m_pos = 0;
    };

    /// Reads little-endian bit fields from one record, lowest bit first.
    class BitReader
    {
    public:
        BitReader(const uint8_t* data, size_t bytes) : m_data(data), m_bits(bytes * 8) {}

        /// Moves to bit `bit` of the record; false past its end.
        bool SeekBit(size_t bit)
        {
            if (bit > m_bits) return false;
            m_bit = bit;
            return true;
        }

        bool Read(uint32_t count, uint64_t& out)
        {
            if (count > 64 || m_bit > m_bits || count > m_bits - m_bit) return false;
            out = 0;
            for (uint32_t i = 0; i < count; ++i)
            {
                const size_t source = m_bit + i;
                out |= static_cast<uint64_t>((m_data[source >> 3] >> (source & 7)) & 1u) << i;
            }
            m_bit += count;
            return true;
        }

    private:
        const uint8_t* m_data = nullptr;
        size_t m_bits = 0;
        size_t m_bit = 0;
    };
}
