// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes a WDC1, WDC2 or WDC3 table into fixed-size records at their fields' own widths.

#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace wxl_db2::wdc123
{
    /// Records are [id u32][fields in file order][relationship u32 when present], naturally aligned,
    /// so a plain struct mirrors one; string fields hold offsets into `strings`, 0 for none.
    struct Decoded
    {
        uint32_t rowSize = 0;
        std::vector<char> records; // ids.size() * rowSize bytes
        std::vector<int32_t> ids;  // one per record
        std::vector<char> strings; // every section's string table, joined
        bool hasRelationship = false;
    };

    /// `stringSlots` lists where the string fields land in the decoded record (`offsetof(Row, name)`).
    /// Whether the file stores a string as an offset from the string table (WDC1), from the field
    /// itself (WDC2+), or inline in an offset-map record, the slot ends up an offset into `strings`.
    /// False when the data is not a WDC1/2/3 table, holds no record, or has a malformed inline record.
    bool Decode(const uint8_t* data, uint32_t size, Decoded& out, std::span<const uint32_t> stringSlots = {});
}
