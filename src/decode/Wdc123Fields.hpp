// SPDX-License-Identifier: GPL-3.0-or-later
// The decoded record layout of a WDC1/2/3 table and the decoding of one field into it.

#pragma once

#include "Wdc123Sections.hpp"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace wxl_db2::wdc123
{
    /// How one field is stored on disk and where it lands in the decoded record.
    struct FieldMeta
    {
        StorageType storageType = StorageType::None;
        uint32_t fieldOffsetBits = 0;
        uint32_t fieldSizeBits = 0;
        uint32_t elementBytes = 4;  // decoded width of one element: 1, 2, 4 or 8
        uint32_t elementCount = 1;
        uint32_t palletBase = 0;    // BitpackedIndexed(Array): byte offset into the pallet
        int32_t defaultValue = 0;   // CommonData
        bool signExtend = false;    // Bitpacked
        uint32_t outByteOffset = 0; // in the decoded record
        bool isInlineId = false;    // carried by the record's leading id slot instead
        bool isString = false;      // holds a string: an offset into the decoded string table
        std::unordered_map<uint32_t, uint32_t> common; // CommonData: id -> value
    };

    /// The decoded record: [id u32][fields in file order at their own widths][relationship u32],
    /// with natural C alignment, so a plain struct can mirror it.
    struct Layout
    {
        uint32_t rowSize = 0;
        uint32_t idOffset = 0;
        uint32_t relOffset = 0;
    };

    Layout BuildLayout(const Parsed& parsed, bool hasRelationship, std::vector<FieldMeta>& fields);

    /// Writes one field of the on-disk record `record` into `decoded`.
    void DecodeField(const FieldMeta& field, const Parsed& parsed, const uint8_t* record, int32_t id, char* decoded);

    /// Bytes an uncompressed field occupies in the record, all elements together.
    uint32_t UncompressedBytes(const FieldMeta& field);

    /// Writes an uncompressed field whose first byte is at `source` into `decoded`.
    void DecodeUncompressed(const FieldMeta& field, const uint8_t* source, char* decoded);

    /// A record's id: from the section's id list, else from the id field, else its index.
    int32_t ResolveId(const Parsed& parsed, const std::vector<FieldMeta>& fields, const Section& sec,
                      const uint8_t* record, uint32_t recordIndex);

    /// Writes the low `width` bytes of `value`, little-endian.
    void WriteValue(char* dst, uint32_t width, uint64_t value);
}
