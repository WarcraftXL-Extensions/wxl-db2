// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 metadata blocks (sections, fields, columns, pallets, common data) and per-field decoding.

#pragma once

#include "ByteCursor.hpp"
#include "Wdc5Format.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace wxl_db2::wdc5
{
    using CommonMap = std::unordered_map<uint32_t, uint32_t>; // row id -> value

    /// Everything between the header and the first section's records.
    struct Metadata
    {
        std::vector<SectionHeader> sections;
        std::vector<FieldMeta> fields;
        std::vector<ColumnMeta> columns;
        std::vector<std::vector<uint32_t>> pallets; // per column, empty unless Pallet/PalletArray
        std::vector<CommonMap> commons;             // per column, empty unless Common
    };

    /// Reads the metadata blocks that follow the header; leaves `cursor` before the first section.
    bool ReadMetadata(ByteCursor& cursor, const Header& header, Metadata& out, std::string* error);

    /// Elements the column stores for one row: the declared count, or the pallet entry width.
    uint16_t ColumnElements(const ColumnMeta& column, uint16_t declared);

    /// Decodes one field of one row into `values[0..elements)`.
    bool DecodeField(BitReader& bits, uint32_t rowId, const Metadata& meta, size_t field, uint16_t elements,
                     uint32_t* values, std::string* error);
}
