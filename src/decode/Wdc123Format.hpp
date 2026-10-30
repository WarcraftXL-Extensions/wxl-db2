// SPDX-License-Identifier: GPL-3.0-or-later
// The WDC1, WDC2 and WDC3 file layouts: headers, section headers and per-field storage info.

#pragma once

#include <cstdint>

namespace wxl_db2::wdc123
{
    constexpr uint32_t kMagicWdc1 = 0x31434457; // "WDC1"
    constexpr uint32_t kMagicWdc2 = 0x32434457; // "WDC2"
    constexpr uint32_t kMagic1Slc = 0x434C5331; // "1SLC", read as WDC2
    constexpr uint32_t kMagicWdc3 = 0x33434457; // "WDC3"

    constexpr uint16_t kFlagOffsetMap = 0x01; // variable-length records reached through an offset map

    constexpr uint32_t kIdBytes = 4;
    constexpr uint32_t kCopyEntryBytes = 8;           // new id, source id
    constexpr uint32_t kOffsetMapEntryBytes = 6;      // u32 file offset, u16 size
    constexpr uint32_t kRelationshipHeaderBytes = 12; // entry count, min id, max id

    enum class StorageType : uint32_t
    {
        None = 0,                  // bytes inline in the record
        Bitpacked = 1,             // a bit field in the record
        CommonData = 2,            // a default value, overridden per id
        BitpackedIndexed = 3,      // a packed index into the pallet
        BitpackedIndexedArray = 4, // a packed index into the pallet, expanding to an array
    };

#pragma pack(push, 1)
    struct FieldStructure
    {
        int16_t size;      // the field's width is (32 - size) / 8 bytes
        uint16_t position; // byte offset in the record
    };

    struct FieldStorageInfo
    {
        uint16_t fieldOffsetBits;
        uint16_t fieldSizeBits;      // all elements together
        uint32_t additionalDataSize; // bytes in the pallet or common data
        uint32_t storageType;        // a StorageType
        uint32_t p1;                 // CommonData: the default value
        uint32_t p2;
        uint32_t p3; // Bitpacked: bit 0 = signed; BitpackedIndexedArray: element count
    };

    struct Wdc1Header
    {
        uint32_t magic, recordCount, fieldCount, recordSize, stringTableSize;
        uint32_t tableHash, layoutHash, minId, maxId, locale, copyTableSize;
        uint16_t flags, idIndex;
        uint32_t totalFieldCount, bitpackedDataOffset, lookupColumnCount, offsetMapOffset;
        uint32_t idListSize, fieldStorageInfoSize, commonDataSize, palletDataSize, relationshipDataSize;
    };

    struct Wdc23Header
    {
        uint32_t magic, recordCount, fieldCount, recordSize, stringTableSize;
        uint32_t tableHash, layoutHash, minId, maxId, locale;
        uint16_t flags, idIndex;
        uint32_t totalFieldCount, bitpackedDataOffset, lookupColumnCount;
        uint32_t fieldStorageInfoSize, commonDataSize, palletDataSize, sectionCount;
    };

    struct Wdc2Section
    {
        uint64_t tactKeyHash;
        uint32_t fileOffset, recordCount, stringTableSize, copyTableSize;
        uint32_t offsetMapOffset, idListSize, relationshipDataSize;
    };

    struct Wdc3Section
    {
        uint64_t tactKeyHash;
        uint32_t fileOffset, recordCount, stringTableSize, offsetRecordsEnd;
        uint32_t idListSize, relationshipDataSize, offsetMapIdCount, copyTableCount;
    };
#pragma pack(pop)
}
