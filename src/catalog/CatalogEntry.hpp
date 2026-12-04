// SPDX-License-Identifier: GPL-3.0-or-later
// What the generated catalogue (src/catalog/gen, tools/catalog) says of one table: the declaration the decoder reads,
// and where each kept field goes in the table's row struct (wxl/db2/<Table>.h in the SDK).

#pragma once

#include "table/Db2Table.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace wxl_db2::catalog
{
    /// How a kept field reads: a value's 32 bits, a float's, or a string (inline in a sparse table's records, read
    /// only declared: Field::string).
    enum class Kind : uint8_t
    {
        Value,
        Float,
        String,
        SparseString,
    };

    /// A kept field: its physical field, its elements, its kind and its place in the row struct.
    struct Column
    {
        uint16_t field = 0;
        uint16_t elements = 1;
        Kind kind = Kind::Value;
        uint16_t offset = 0;
    };

    /// A child table's key: the file's relationship block (RelationSource::ParentId) or a physical field
    /// (RelationSource::Field), and its place in the row struct. `present` false: the table has no parent.
    struct Parent
    {
        bool present = false;
        RelationSource source = RelationSource::ParentId;
        uint16_t field = 0; // RelationSource::Field only
        uint16_t offset = 0;
    };

    /// The FindBy<Field> and FindAllBy<Field> entries of the table's API: the physical field they match, in the function
    /// table's order.
    struct Lookup
    {
        std::string_view name;
        uint16_t field = 0;
    };

    /// One table of the catalogue. `id` is the table's id at the wxl.db2 entry point.
    struct Entry
    {
        uint32_t id = 0;
        std::string_view name;
        uint32_t apiVersion = 0;
        const Definition* definition = nullptr;
        uint16_t rowSize = 0;
        std::span<const Column> columns;
        Parent parent{};
        std::span<const Lookup> lookups{};
    };
}
