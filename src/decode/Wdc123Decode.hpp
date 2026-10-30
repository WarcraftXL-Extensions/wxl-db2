// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes a WDC1, WDC2 or WDC3 table into fixed-size records at their fields' own widths.

#pragma once

#include <cstdint>
#include <vector>

namespace wxl_db2::wdc123
{
    /// Records are [id u32][fields in file order][relationship u32 when present], naturally aligned,
    /// so a plain struct mirrors one; string fields hold offsets into `strings`.
    struct Decoded
    {
        uint32_t rowSize = 0;
        std::vector<char> records; // ids.size() * rowSize bytes
        std::vector<int32_t> ids;  // one per record
        std::vector<char> strings; // every section's string table, joined
        bool hasRelationship = false;
    };

    /// `stringColumns` lists the field indices holding string offsets; WDC2+ and multi-section files
    /// store them relative to the field, so they are rebased onto `strings`. False when the data is
    /// not a WDC1/2/3 table or holds no record.
    bool Decode(const uint8_t* data, uint32_t size, Decoded& out, const uint32_t* stringColumns,
                uint32_t stringColumnCount);
}
