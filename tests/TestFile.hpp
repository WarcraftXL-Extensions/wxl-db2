// SPDX-License-Identifier: GPL-3.0-or-later
// What the decoder tests share: a failure counter with its check macro, and a file built in memory.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

inline int g_failures = 0;

#define WXL_CHECK(cond)                                                     \
    do                                                                      \
    {                                                                       \
        if (!(cond))                                                        \
        {                                                                   \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            ++g_failures;                                                   \
        }                                                                   \
    } while (0)

/// A file under construction.
struct Bytes
{
    std::vector<uint8_t> data;

    template <class T>
    size_t Put(const T& value)
    {
        const size_t at = data.size();
        data.resize(at + sizeof(T));
        std::memcpy(data.data() + at, &value, sizeof(T));
        return at;
    }

    template <class T>
    void PutAt(size_t at, const T& value) { std::memcpy(data.data() + at, &value, sizeof(T)); }

    void PutBytes(const void* bytes, size_t size)
    {
        const auto* p = static_cast<const uint8_t*>(bytes);
        data.insert(data.end(), p, p + size);
    }

    uint32_t Size() const { return static_cast<uint32_t>(data.size()); }
};
