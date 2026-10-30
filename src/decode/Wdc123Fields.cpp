// SPDX-License-Identifier: GPL-3.0-or-later
// WDC1/2/3 field storage: the decoded layout and the reading of each storage type.

#include "Wdc123Fields.hpp"

namespace wxl_db2::wdc123
{
    namespace
    {
        constexpr int32_t kFieldSizeBase = 32; // FieldStructure::size stores 32 - width in bits
        constexpr uint32_t kMaxValueBytes = 8;
        constexpr uint32_t kBitsPerByte = 8;
        constexpr uint32_t kSignedFlag = 0x01;     // FieldStorageInfo::p3 of a Bitpacked field
        constexpr uint32_t kCommonEntryBytes = 8;  // id, value

        /// Little-endian bit field of up to 57 bits, enough for every packed DB2 field.
        uint64_t ReadBits(const uint8_t* p, uint32_t bitOffset, uint32_t bitCount)
        {
            if (bitCount == 0) return 0;
            const uint32_t byteIndex = bitOffset >> 3;
            const uint32_t shift = bitOffset & 7;
            const uint32_t need = (bitCount + shift + 7) >> 3;
            uint64_t v = 0;
            for (uint32_t i = 0; i < need && i < kMaxValueBytes; ++i)
                v |= static_cast<uint64_t>(p[byteIndex + i]) << (kBitsPerByte * i);
            v >>= shift;
            if (bitCount < 64) v &= (uint64_t{1} << bitCount) - 1;
            return v;
        }

        uint64_t ReadBytes(const uint8_t* src, uint32_t count)
        {
            uint64_t v = 0;
            for (uint32_t b = 0; b < count && b < kMaxValueBytes; ++b) v |= static_cast<uint64_t>(src[b]) << (kBitsPerByte * b);
            return v;
        }

        int32_t SignExtend(uint64_t v, uint32_t bits)
        {
            if (bits == 0 || bits >= 32) return static_cast<int32_t>(v);
            const uint64_t m = uint64_t{1} << (bits - 1);
            return static_cast<int32_t>((v ^ m) - m);
        }

        uint32_t AlignUp(uint32_t offset, uint32_t alignment) { return (offset + alignment - 1) & ~(alignment - 1); }

        /// The C member width that holds a field of `bytes` bytes.
        uint32_t StandardWidth(uint32_t bytes)
        {
            if (bytes <= 1) return 1;
            if (bytes == 2) return 2;
            if (bytes <= 4) return 4;
            return 8;
        }

        const uint32_t* Pallet(const Parsed& parsed, const FieldMeta& field)
        {
            return reinterpret_cast<const uint32_t*>(parsed.palletData + field.palletBase);
        }

        /// Fills the storage-specific part of `field`; the cursors walk the pallet and common data.
        void DescribeStorage(const FieldStorageInfo& info, uint32_t diskBytes, const Parsed& parsed,
                             uint32_t& palletCursor, uint32_t& commonCursor, FieldMeta& field)
        {
            field.elementCount = 1;
            switch (field.storageType)
            {
                case StorageType::None:
                {
                    const uint32_t elementBits = diskBytes * kBitsPerByte;
                    const uint32_t totalBits = info.fieldSizeBits ? info.fieldSizeBits : elementBits;
                    field.elementCount = elementBits ? totalBits / elementBits : 1;
                    if (field.elementCount == 0) field.elementCount = 1;
                    break;
                }
                case StorageType::CommonData:
                {
                    field.defaultValue = static_cast<int32_t>(info.p1);
                    const uint32_t count = info.additionalDataSize / kCommonEntryBytes;
                    const auto* entries = reinterpret_cast<const uint32_t*>(parsed.commonData + commonCursor);
                    for (uint32_t k = 0; k < count; ++k) field.common[entries[2 * k]] = entries[2 * k + 1];
                    commonCursor += info.additionalDataSize;
                    break;
                }
                case StorageType::Bitpacked:
                    field.signExtend = (info.p3 & kSignedFlag) != 0;
                    break;
                case StorageType::BitpackedIndexed:
                    field.palletBase = palletCursor;
                    palletCursor += info.additionalDataSize;
                    break;
                case StorageType::BitpackedIndexedArray:
                    field.elementCount = info.p3 ? info.p3 : 1;
                    field.palletBase = palletCursor;
                    palletCursor += info.additionalDataSize;
                    break;
            }
        }

        /// Bytes one element of an uncompressed field occupies in the record.
        uint32_t ElementDiskBytes(const FieldMeta& field)
        {
            const uint32_t bytes = field.fieldSizeBits && field.elementCount
                                       ? field.fieldSizeBits / kBitsPerByte / field.elementCount
                                       : field.elementBytes;
            return bytes ? bytes : field.elementBytes;
        }

        /// The scalar value of one field, for an id stored inline.
        int32_t ReadScalar(const FieldMeta& field, const Parsed& parsed, const uint8_t* record)
        {
            switch (field.storageType)
            {
                case StorageType::None:
                {
                    uint32_t diskBytes = field.fieldSizeBits ? field.fieldSizeBits / kBitsPerByte : field.elementBytes;
                    if (diskBytes == 0 || diskBytes > kMaxValueBytes) diskBytes = 4;
                    return static_cast<int32_t>(ReadBytes(record + field.fieldOffsetBits / kBitsPerByte, diskBytes));
                }
                case StorageType::Bitpacked:
                    return static_cast<int32_t>(ReadBits(record, field.fieldOffsetBits, field.fieldSizeBits));
                case StorageType::BitpackedIndexed:
                {
                    const uint64_t index = ReadBits(record, field.fieldOffsetBits, field.fieldSizeBits);
                    return static_cast<int32_t>(Pallet(parsed, field)[index]);
                }
                default:
                    return 0;
            }
        }
    }

    void WriteValue(char* dst, uint32_t width, uint64_t value)
    {
        for (uint32_t b = 0; b < width && b < kMaxValueBytes; ++b)
            dst[b] = static_cast<char>((value >> (kBitsPerByte * b)) & 0xFF);
    }

    Layout BuildLayout(const Parsed& parsed, bool hasRelationship, std::vector<FieldMeta>& fields)
    {
        fields.resize(parsed.fieldInfoCount);
        const bool inlineId = !parsed.hasIdList;
        uint32_t palletCursor = 0, commonCursor = 0;

        Layout layout;
        uint32_t offset = sizeof(uint32_t); // the id slot comes first
        uint32_t maxAlign = 4;
        for (uint32_t i = 0; i < parsed.fieldInfoCount; ++i)
        {
            const FieldStorageInfo& info = parsed.fieldInfo[i];
            FieldMeta& field = fields[i];
            field.storageType = static_cast<StorageType>(info.storageType);
            field.fieldOffsetBits = info.fieldOffsetBits;
            field.fieldSizeBits = info.fieldSizeBits;

            uint32_t diskBytes = 4;
            if (i < parsed.totalFieldCount && parsed.fieldStruct)
            {
                diskBytes = static_cast<uint32_t>((kFieldSizeBase - parsed.fieldStruct[i].size) / 8);
                if (diskBytes == 0) diskBytes = 4;
            }
            field.elementBytes = StandardWidth(diskBytes);
            DescribeStorage(info, diskBytes, parsed, palletCursor, commonCursor, field);

            if (inlineId && i == parsed.idIndex)
            {
                field.isInlineId = true;
                continue;
            }
            if (field.elementBytes > maxAlign) maxAlign = field.elementBytes;
            offset = AlignUp(offset, field.elementBytes);
            field.outByteOffset = offset;
            offset += field.elementBytes * field.elementCount;
        }

        if (hasRelationship)
        {
            offset = AlignUp(offset, 4);
            layout.relOffset = offset;
            offset += sizeof(uint32_t);
        }
        layout.rowSize = AlignUp(offset, maxAlign);
        return layout;
    }

    void DecodeField(const FieldMeta& field, const Parsed& parsed, const uint8_t* record, int32_t id, char* decoded)
    {
        if (field.isInlineId) return;
        char* dst = decoded + field.outByteOffset;
        switch (field.storageType)
        {
            case StorageType::None:
                DecodeUncompressed(field, record + field.fieldOffsetBits / kBitsPerByte, decoded);
                break;
            case StorageType::Bitpacked:
            {
                const uint64_t v = ReadBits(record, field.fieldOffsetBits, field.fieldSizeBits);
                const int32_t value = field.signExtend ? SignExtend(v, field.fieldSizeBits) : static_cast<int32_t>(v);
                WriteValue(dst, field.elementBytes, static_cast<uint32_t>(value));
                break;
            }
            case StorageType::CommonData:
            {
                const auto it = field.common.find(static_cast<uint32_t>(id));
                const int32_t value = it != field.common.end() ? static_cast<int32_t>(it->second) : field.defaultValue;
                WriteValue(dst, field.elementBytes, static_cast<uint32_t>(value));
                break;
            }
            case StorageType::BitpackedIndexed:
            {
                const uint64_t index = ReadBits(record, field.fieldOffsetBits, field.fieldSizeBits);
                WriteValue(dst, field.elementBytes, Pallet(parsed, field)[index]);
                break;
            }
            case StorageType::BitpackedIndexedArray:
            {
                const uint64_t index = ReadBits(record, field.fieldOffsetBits, field.fieldSizeBits);
                for (uint32_t a = 0; a < field.elementCount; ++a)
                    WriteValue(dst + a * field.elementBytes, field.elementBytes,
                               Pallet(parsed, field)[index * field.elementCount + a]);
                break;
            }
        }
    }

    uint32_t UncompressedBytes(const FieldMeta& field) { return ElementDiskBytes(field) * field.elementCount; }

    void DecodeUncompressed(const FieldMeta& field, const uint8_t* source, char* decoded)
    {
        const uint32_t diskBytes = ElementDiskBytes(field);
        char* dst = decoded + field.outByteOffset;
        for (uint32_t e = 0; e < field.elementCount; ++e)
            WriteValue(dst + e * field.elementBytes, field.elementBytes, ReadBytes(source + e * diskBytes, diskBytes));
    }

    int32_t ResolveId(const Parsed& parsed, const std::vector<FieldMeta>& fields, const Section& sec,
                      const uint8_t* record, uint32_t recordIndex)
    {
        if (sec.idList && recordIndex < sec.idListCount) return static_cast<int32_t>(sec.idList[recordIndex]);
        if (parsed.idIndex < fields.size()) return ReadScalar(fields[parsed.idIndex], parsed, record);
        return static_cast<int32_t>(recordIndex);
    }
}
