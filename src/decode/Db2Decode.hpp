// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <vector>

// DB2 (WDC1 / WDC2 / WDC3) decoder. Reads a .db2 file and normalises every record into a
// flat array of 4-byte columns. Implements the field storage model:
//   - storage type 0 (none):                   field bytes are inline in the record.
//   - storage type 1 (bitpacked):              field is a bitfield in the record.
//   - storage type 2 (common data):            field is a default value, overridden per-id in common_data.
//   - storage type 3 (bitpacked indexed):      field is a bitpacked index into pallet_data.
//   - storage type 4 (bitpacked indexed array):field is one index that expands to an array in pallet_data.
// It also resolves the id list / inline id, copy table (duplicated rows), relationship map (appended as a
// trailing column) and multiple sections.
//
// Each field keeps its native width (a uint16 stays 2 bytes, a uint8 stays 1 byte, an array stays
// consecutive elements), laid out with natural C alignment so a Definition row struct matches the decoded
// record. Strings stay as offsets into the reconstructed string table (see DB2File::Str).
//
// wxl-db2's second DB2 reader: Wdc5.hpp/cpp handles WDC5 declaratively (named fields via Definition);
// this one handles the older WDC1/2/3 family the retail path-table DB2s (TextureFilePath.db2,
// ModelFilePath.db2, TextureFileData.db2) ship as, including inline string columns Wdc5 has no concept
// of. Named Decode (not Db2) to avoid colliding with Db2.hpp on a case-insensitive filesystem.
namespace wxl::features::db2
{
    struct DB2Decoded
    {
        uint32_t             rowSize = 0;  // decoded bytes per record (column count * 4, plus relationship)
        std::vector<char>    records;      // rowCount * rowSize
        std::vector<int32_t> ids;          // rowCount
        std::vector<char>    strings;      // reconstructed string table
        bool                 hasRelationship = false; // a trailing relationship column was appended
    };

    // Decode the file bytes into out. stringColumns/stringColumnCount may be null/0 (see DB2File).
    // Returns false (and leaves out cleared) if the data is not a supported DB2 or is malformed.
    bool DecodeDB2(const uint8_t* data, uint32_t size, DB2Decoded& out, const uint32_t* stringColumns,
                   uint32_t stringColumnCount);
}
