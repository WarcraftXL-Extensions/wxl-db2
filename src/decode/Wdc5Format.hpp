// SPDX-License-Identifier: GPL-3.0-or-later
// The WDC5 file layout: header, section headers, per-field metadata and the column compressions.

#pragma once

#include <cstdint>

namespace wxl_db2::wdc5
{
    constexpr uint32_t kMagic = 0x35434457u; // "WDC5"

    constexpr uint16_t kFlagSparse = 0x0001u;       // records reached through an offset map
    constexpr uint16_t kFlagSecondaryKey = 0x0002u; // relationship entries keyed by row id, not index
    constexpr uint16_t kFlagNonInlineId = 0x0004u;  // ids come from each section's id list

    enum class Compression : uint32_t
    {
        None = 0,
        Immediate = 1,
        Common = 2,
        Pallet = 3,
        PalletArray = 4,
        SignedImmediate = 5,
    };

#pragma pack(push, 1)
    struct Header
    {
        uint32_t magic;
        uint32_t schemaVersion;
        char schema[128];
        uint32_t recordCount;
        uint32_t fieldCount;
        uint32_t recordSize;
        uint32_t stringTableSize;
        uint32_t tableHash;
        uint32_t layoutHash;
        int32_t minId;
        int32_t maxId;
        uint32_t locale;
        uint16_t flags;
        uint16_t idIndex;
        uint32_t totalFieldCount;
        uint32_t bitpackedDataOffset;
        uint32_t lookupColumnCount;
        uint32_t fieldStorageInfoSize;
        uint32_t commonDataSize;
        uint32_t palletDataSize;
        uint32_t sectionCount;
    };

    struct SectionHeader
    {
        uint64_t tactKeyLookup; // non-zero: the section is encrypted and has an encrypted-id list
        uint32_t fileOffset;
        uint32_t recordCount;
        uint32_t stringTableSize;
        uint32_t offsetRecordsEnd;
        uint32_t idListSize;
        uint32_t relationshipDataSize;
        uint32_t offsetMapIdCount;
        uint32_t copyTableCount;
    };

    struct FieldMeta
    {
        int16_t bits; // 32 - the field's width in bits
        uint16_t offset;
    };

    struct ColumnMeta
    {
        uint16_t recordOffsetBits;
        uint16_t sizeBits;
        uint32_t additionalDataSize; // bytes of pallet or common data this column owns
        uint32_t compression;        // a Compression
        uint32_t value1;             // Common: the default value
        uint32_t value2;             // the packed width in bits
        uint32_t value3;             // PalletArray: elements per entry
    };

    struct ReferenceEntry
    {
        uint32_t id;
        uint32_t index;
    };
#pragma pack(pop)

    // section_count occupies bytes 200..203, so the fixed header is 204 bytes.
    static_assert(sizeof(Header) == 204);
    static_assert(sizeof(SectionHeader) == 40);
    static_assert(sizeof(FieldMeta) == 4);
    static_assert(sizeof(ColumnMeta) == 24);
    static_assert(sizeof(ReferenceEntry) == 8);
}
