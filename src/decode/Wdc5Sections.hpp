// SPDX-License-Identifier: GPL-3.0-or-later
// What the dense and the sparse WDC5 decoders share: the header and section checks and each section's block reads.

#pragma once

#include "ByteCursor.hpp"
#include "Wdc5Columns.hpp"
#include "Wdc5Format.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wxl_db2::wdc5::detail
{
    constexpr uint32_t kIdBytes = 4;
    constexpr uint32_t kStringBytes = 4; // a string field is an uncompressed 32-bit distance

    using CopyList = std::vector<std::pair<uint32_t, uint32_t>>; // destination id, source id

    /// One section's blocks, read in file order.
    struct SectionData
    {
        const uint8_t* records = nullptr;
        const char* strings = nullptr; // the section's string block, right after its records
        std::vector<uint32_t> ids;
        std::unordered_map<uint32_t, uint32_t> parentByKey; // record index or row id -> parent id
    };

    /// One record of a sparse section: where it starts in the file and its bytes, 0 when the id has no record.
    struct SparseEntry
    {
        uint32_t offset = 0;
        uint16_t size = 0;
    };

    bool CheckHeader(const Header& header, size_t shapeCount, uint32_t expectedLayoutHash, std::string* error);

    /// Each section lies in the file and the sections state what the header does; `strings` is their string bytes.
    bool CheckSections(const Header& header, const Metadata& meta, size_t size, uint64_t& strings, std::string* error);

    /// A dense section's records, strings, id list, copies and relationships.
    bool ReadSection(ByteCursor& cursor, const Header& header, const SectionHeader& section, SectionData& out,
                     CopyList& copies, std::string* error);

    /// A sparse section's blocks after its records.
    bool ReadSparseSection(ByteCursor& cursor, const Header& header, const SectionHeader& section, SectionData& out,
                           std::vector<SparseEntry>& entries, CopyList& copies, std::string* error);

    /// The bytes of each element of a sparse field.
    bool SparseWidth(const FieldMeta& field, const ColumnMeta& column, size_t index, uint32_t& bytes, std::string* error);
}
