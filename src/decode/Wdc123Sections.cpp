// SPDX-License-Identifier: GPL-3.0-or-later
// Locates the blocks of a WDC1, WDC2 or WDC3 file; the field decoder reads them afterwards.

#include "Wdc123Sections.hpp"

namespace wxl_db2::wdc123
{
    namespace
    {
        template <class T>
        const T* At(const uint8_t* data, uint32_t offset)
        {
            return reinterpret_cast<const T*>(data + offset);
        }

        /// Fixed-size records followed by the section's string table; returns the offset after both.
        uint32_t ReadRecordBlock(const uint8_t* data, uint32_t at, uint32_t recordCount, uint32_t recordSize,
                                 uint32_t stringSize, Section& sec)
        {
            sec.records = data + at;
            sec.recordCount = recordCount;
            sec.recordsFileOffset = at;
            at += recordCount * recordSize;
            sec.stringFileOffset = at;
            sec.stringSize = stringSize;
            return at + stringSize;
        }

        /// WDC1/WDC2 offset map: one entry per id from minId to maxId, empty entries skipped.
        uint32_t ReadDenseOffsetMap(const uint8_t* data, uint32_t at, uint32_t minId, uint32_t maxId, Section& sec)
        {
            const uint32_t entries = maxId >= minId ? maxId - minId + 1 : 0;
            for (uint32_t i = 0; i < entries; ++i, at += kOffsetMapEntryBytes)
            {
                const uint32_t offset = *At<uint32_t>(data, at);
                const uint16_t length = *At<uint16_t>(data, at + sizeof(uint32_t));
                if (offset != 0 && length != 0) sec.offsetMap.emplace_back(offset, length);
            }
            sec.recordCount = static_cast<uint32_t>(sec.offsetMap.size());
            return at;
        }

        /// WDC3 offset map: `count` entries, then one id per entry; returns the offset after both.
        uint32_t ReadSparseOffsetMap(const uint8_t* data, uint32_t at, uint32_t count, Section& sec)
        {
            const uint32_t* ids = At<uint32_t>(data, at + count * kOffsetMapEntryBytes);
            for (uint32_t i = 0; i < count; ++i)
            {
                const uint32_t entry = at + i * kOffsetMapEntryBytes;
                sec.offsetMap.emplace_back(*At<uint32_t>(data, entry), *At<uint16_t>(data, entry + sizeof(uint32_t)));
                sec.offsetMapIds.push_back(ids[i]);
            }
            sec.recordCount = count;
            return at + count * (kOffsetMapEntryBytes + kIdBytes);
        }

        void ReadIdList(const uint8_t* data, uint32_t at, uint32_t bytes, Section& sec, Parsed& out)
        {
            sec.idList = At<uint32_t>(data, at);
            sec.idListCount = bytes / kIdBytes;
            out.hasIdList = true;
        }

        void ReadCopyTable(const uint8_t* data, uint32_t at, uint32_t count, Section& sec)
        {
            const uint32_t* entries = At<uint32_t>(data, at);
            for (uint32_t i = 0; i < count; ++i) sec.copyTable.emplace_back(entries[2 * i], entries[2 * i + 1]);
        }

        void ReadRelationships(const uint8_t* data, uint32_t at, Section& sec)
        {
            const uint32_t count = *At<uint32_t>(data, at);
            const uint32_t* entries = At<uint32_t>(data, at + kRelationshipHeaderBytes);
            for (uint32_t i = 0; i < count; ++i) sec.relationship[entries[2 * i + 1]] = entries[2 * i];
        }

        template <class Header>
        void ReadCommonHeader(const Header& h, uint32_t version, Parsed& out)
        {
            out.version = version;
            out.recordSize = h.recordSize;
            out.totalFieldCount = h.totalFieldCount;
            out.idIndex = h.idIndex;
            out.minId = static_cast<int32_t>(h.minId);
        }

        /// Field storage info, then the pallet and common data blocks; returns the offset after them.
        template <class Header>
        uint32_t ReadFieldBlocks(const uint8_t* data, uint32_t at, const Header& h, Parsed& out)
        {
            out.fieldInfo = At<FieldStorageInfo>(data, at);
            out.fieldInfoCount = h.fieldStorageInfoSize / sizeof(FieldStorageInfo);
            at += h.fieldStorageInfoSize;
            out.palletData = data + at;
            at += h.palletDataSize;
            out.commonData = data + at;
            return at + h.commonDataSize;
        }

        bool ParseWdc1(const uint8_t* data, uint32_t size, Parsed& out)
        {
            if (size < sizeof(Wdc1Header)) return false;
            const auto& h = *At<Wdc1Header>(data, 0);
            ReadCommonHeader(h, 1, out);

            uint32_t at = sizeof(Wdc1Header);
            out.fieldStruct = At<FieldStructure>(data, at);
            at += h.totalFieldCount * sizeof(FieldStructure);

            Section sec;
            if (h.flags & kFlagOffsetMap)
                at = ReadDenseOffsetMap(data, h.offsetMapOffset, h.minId, h.maxId, sec);
            else
                at = ReadRecordBlock(data, at, h.recordCount, h.recordSize, h.stringTableSize, sec);

            if (h.idListSize)
            {
                ReadIdList(data, at, h.idListSize, sec, out);
                at += h.idListSize;
            }
            if (h.copyTableSize)
            {
                ReadCopyTable(data, at, h.copyTableSize / kCopyEntryBytes, sec);
                at += h.copyTableSize;
            }
            at = ReadFieldBlocks(data, at, h, out);
            if (h.relationshipDataSize) ReadRelationships(data, at, sec);

            out.sections.push_back(std::move(sec));
            return true;
        }

        Section ReadWdc2Section(const uint8_t* data, const Wdc23Header& h, const Wdc2Section& sh, Parsed& out)
        {
            Section sec;
            uint32_t at = sh.fileOffset;
            if (h.flags & kFlagOffsetMap)
            {
                sec.recordsFileOffset = at;
                at = ReadDenseOffsetMap(data, sh.offsetMapOffset, h.minId, h.maxId, sec);
            }
            else
            {
                at = ReadRecordBlock(data, at, sh.recordCount, h.recordSize, sh.stringTableSize, sec);
            }
            if (sh.idListSize)
            {
                ReadIdList(data, at, sh.idListSize, sec, out);
                at += sh.idListSize;
            }
            if (sh.copyTableSize)
            {
                ReadCopyTable(data, at, sh.copyTableSize / kCopyEntryBytes, sec);
                at += sh.copyTableSize;
            }
            if (sh.relationshipDataSize) ReadRelationships(data, at, sec);
            return sec;
        }

        Section ReadWdc3Section(const uint8_t* data, const Wdc23Header& h, const Wdc3Section& sh, Parsed& out)
        {
            Section sec;
            uint32_t at = sh.fileOffset;
            const bool offsetMap = (h.flags & kFlagOffsetMap) != 0;
            if (offsetMap)
            {
                sec.recordsFileOffset = at;
                at = sh.offsetRecordsEnd;
            }
            else
            {
                at = ReadRecordBlock(data, at, sh.recordCount, h.recordSize, sh.stringTableSize, sec);
            }
            if (sh.idListSize)
            {
                ReadIdList(data, at, sh.idListSize, sec, out);
                at += sh.idListSize;
            }
            if (sh.copyTableCount)
            {
                ReadCopyTable(data, at, sh.copyTableCount, sec);
                at += sh.copyTableCount * kCopyEntryBytes;
            }
            if (offsetMap) at = ReadSparseOffsetMap(data, at, sh.offsetMapIdCount, sec);
            if (sh.relationshipDataSize) ReadRelationships(data, at, sec);
            return sec;
        }

        bool ParseWdc23(const uint8_t* data, uint32_t size, uint32_t version, Parsed& out)
        {
            if (size < sizeof(Wdc23Header)) return false;
            const auto& h = *At<Wdc23Header>(data, 0);
            ReadCommonHeader(h, version, out);

            uint32_t at = sizeof(Wdc23Header);
            const uint8_t* sectionHeaders = data + at;
            at += h.sectionCount * (version == 3 ? sizeof(Wdc3Section) : sizeof(Wdc2Section));
            out.fieldStruct = At<FieldStructure>(data, at);
            at += h.totalFieldCount * sizeof(FieldStructure);
            ReadFieldBlocks(data, at, h, out);

            for (uint32_t s = 0; s < h.sectionCount; ++s)
            {
                if (version == 3)
                    out.sections.push_back(ReadWdc3Section(data, h, reinterpret_cast<const Wdc3Section*>(sectionHeaders)[s], out));
                else
                    out.sections.push_back(ReadWdc2Section(data, h, reinterpret_cast<const Wdc2Section*>(sectionHeaders)[s], out));
            }
            return true;
        }
    }

    bool Parse(const uint8_t* data, uint32_t size, Parsed& out)
    {
        if (size < sizeof(uint32_t)) return false;
        switch (*At<uint32_t>(data, 0))
        {
            case kMagicWdc1: return ParseWdc1(data, size, out);
            case kMagicWdc2:
            case kMagic1Slc: return ParseWdc23(data, size, 2, out);
            case kMagicWdc3: return ParseWdc23(data, size, 3, out);
            default: return false;
        }
    }
}
