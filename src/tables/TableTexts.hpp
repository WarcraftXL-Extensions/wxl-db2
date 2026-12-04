// SPDX-License-Identifier: GPL-3.0-or-later
// A table's texts: its strings packed in the client's block shape, and FileDataID columns' paths.

#pragma once

#include "tables/Binding.hpp"
#include "tables/NativeTable.hpp"

#include <cstdint>
#include <deque>
#include <string>

namespace wxl_db2::tables
{
    /// The text a record's string member points to: the SDK's views type every pointer member void*.
    inline const char* TextOf(const void* field)
    {
        return static_cast<const char*>(field);
    }

    /// The value of a record's string member for `text` (the views type it void*; the text stays the caller's).
    inline void* FieldOf(const char* text)
    {
        return const_cast<char*>(text);
    }

    /// The path a FileDataID gives `column`'s field, kept in `texts` until the table's strings are packed: the
    /// canonical name ('\' separators), without the column's folder when it starts with it (any case), else
    /// "fdid\<id>.<extension>". `named` tells which; id 0 gives "".
    /// The file column of `binding` at a record offset (an unlisted one: the whole name, no extension).
    const FileColumn& FileOf(const TableBinding& binding, uint16_t offset, int16_t column = -1);

    /// Every bound text packed once into one block shaped as the client's: "" first, each text once. With a
    /// `prefix` (the client's own block), the block starts with its bytes unchanged and the texts follow them.
    bool PackStrings(uint8_t* records, uint32_t rows, const TableBinding& binding, const char* file, int32_t line,
                     ClientTable const& table, Report& report, const char* prefix = nullptr, size_t prefixBytes = 0);

    const char* FileNameOf(const FileColumn& column, uint32_t id, std::deque<std::string>& texts, bool& named);
}
