// SPDX-License-Identifier: GPL-3.0-or-later
// A retail table bound to a client record: which column fills which field, as tools/bindings writes it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace wxl_db2::tables
{
    /// What a bound field holds: the row's id, a 32-bit value, or a string the client keeps a pointer to.
    enum class Kind : uint8_t
    {
        Id,
        Int,
        Float,
        String,
    };

    /// How a column's stored bits become the field's 32 bits.
    enum class Cast : uint8_t
    {
        Copy,
        Sign8,
        Sign16,
    };

    /// One field element filled from one element of a physical column.
    struct Bound
    {
        uint16_t offset;
        Kind kind;
        uint16_t field;
        uint16_t element;
        Cast cast;
    };

    /// A column whose ids mean something else in the client: its field keeps the constructor's value.
    struct Untranslated
    {
        uint16_t offset;
        uint16_t field;
        const char* column;
        const char* member;
    };

    struct TableBinding
    {
        const char* table;
        const char* file;   // the path the client's archives answer
        uint32_t layout;    // the file layout the binding was written for
        uint32_t recordSize;
        std::span<const uint16_t> shapes;
        std::span<const Bound> bound;
        std::span<const Untranslated> untranslated;
    };
}
