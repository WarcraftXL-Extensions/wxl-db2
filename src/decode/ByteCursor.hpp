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

        /// `count` bits (at most 64) from the current one, lowest first. The bytes they span are read whole, never one
        /// past the last: at most 8 in one little-endian load, and the ninth when 64 bits start inside a byte.
        bool Read(uint32_t count, uint64_t& out)
        {
            if (count > 64 || m_bit > m_bits || count > m_bits - m_bit) return false;
            out = 0;
            if (!count) return true;
            const size_t first = m_bit >> 3;
            const uint32_t shift = static_cast<uint32_t>(m_bit & 7);
            const size_t spanned = ((m_bit + count - 1) >> 3) - first + 1;   // 1 to 9 bytes, all inside the record
            uint64_t low = 0;
            std::memcpy(&low, m_data + first, spanned < 8 ? spanned : 8);
            out = low >> shift;
            if (spanned == 9) out |= static_cast<uint64_t>(m_data[first + 8]) << (64 - shift);   // shift is 1..7 here
            if (count < 64) out &= (uint64_t{1} << count) - 1;
            m_bit += count;
            return true;
        }

    private:
        const uint8_t* m_data = nullptr;
        size_t m_bits = 0;
        size_t m_bit = 0;
    };
}
