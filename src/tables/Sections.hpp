// SPDX-License-Identifier: GPL-3.0-or-later
// A WDC5 file's sections as it lays them out, and the reading of one record's bound fields and strings.

#pragma once

#include "tables/NativeTable.hpp"

#include "decode/ByteCursor.hpp"
#include "decode/Wdc5Columns.hpp"
#include "decode/Wdc5Format.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace wxl_db2::tables::sections
{
    inline constexpr uint32_t kMaxElements = 256;

    /// One section as the file lays it out; `skipped` when it is under a key the file was written without.
    struct Section
    {
        const uint8_t* records = nullptr;
        const char* strings = nullptr;
        uint32_t count = 0;
        uint32_t stringBytes = 0;
        uint32_t firstRecord = 0;   // across every section: string positions count from it
        uint32_t firstString = 0;
        const uint32_t* ids = nullptr;
        bool skipped = false;
    };

    struct Copy
    {
        uint32_t destination, source;
    };

    inline bool Fail(Report& report, const char* why)
    {
        std::snprintf(report.why, sizeof report.why, "%s", why);
        return false;
    }

    inline bool ReadSections(ByteCursor& cursor, const wdc5::Header& header, const wdc5::Metadata& meta,
                      std::vector<Section>& out, std::vector<Copy>& copies, Report& report)
    {
        uint32_t firstRecord = 0, firstString = 0;
        // What the sections state together: no more than the file holds (sections never share bytes), so the rows
        // counted from them are backed by its bytes.
        uint64_t allRecords = 0, allStrings = 0, allIds = 0, allCopies = 0, count = 0;
        for (const wdc5::SectionHeader& s : meta.sections)
        {
            Section section;
            section.count = s.recordCount;
            section.stringBytes = s.stringTableSize;
            section.firstRecord = firstRecord;
            section.firstString = firstString;
            // In 64 bits: the count times the record size can pass 32 and come back as a few bytes.
            const uint64_t stated = uint64_t{s.recordCount} * header.recordSize;
            if (!cursor.Seek(s.fileOffset) || stated > cursor.Size() - cursor.Position())
                return Fail(report, "a section's records lie outside the file");
            // A record of no bytes is backed by its id alone.
            if (!header.recordSize && s.recordCount > s.idListSize / 4)
                return Fail(report, "a section's records hold no bytes and no id each");
            const size_t recordBytes = static_cast<size_t>(stated);
            if (!cursor.Skip(recordBytes))
                return Fail(report, "a section's records lie outside the file");
            section.records = cursor.Data() + s.fileOffset;
            section.strings = reinterpret_cast<const char*>(cursor.Data() + cursor.Position());
            if (!cursor.Skip(s.stringTableSize))
                return Fail(report, "a section's strings lie outside the file");
            if (s.idListSize % 4 || (s.idListSize && s.idListSize / 4 != s.recordCount))
                return Fail(report, "a section's id list does not match its records");
            section.ids = reinterpret_cast<const uint32_t*>(cursor.Data() + cursor.Position());
            if (!cursor.Skip(s.idListSize))
                return Fail(report, "a section's id list lies outside the file");
            if (!s.idListSize)
                section.ids = nullptr;
            for (uint32_t i = 0; i < s.copyTableCount; ++i)
            {
                Copy copy{};
                if (!cursor.Read(copy.destination) || !cursor.Read(copy.source))
                    return Fail(report, "a section's copy table lies outside the file");
                if (copy.destination != copy.source)
                    copies.push_back(copy);
            }
            if (s.offsetMapIdCount)
                return Fail(report, "a sparse section (offset map)");
            if (s.relationshipDataSize && !cursor.Skip(s.relationshipDataSize))
                return Fail(report, "a section's relationships lie outside the file");
            // A section under a key the file was written without holds zero records: left out, counted.
            if (s.tactKeyLookup)
            {
                ++report.encryptedSections;
                section.skipped = std::all_of(section.records, section.records + recordBytes, [](uint8_t b) { return !b; });
                report.encryptedSkipped += section.skipped ? s.recordCount : 0;
            }
            allRecords += stated;
            allStrings += s.stringTableSize;
            allIds += s.idListSize;
            allCopies += uint64_t{s.copyTableCount} * 8;
            if (allRecords > cursor.Size() || allStrings > cursor.Size() || allIds > cursor.Size() || allCopies > cursor.Size())
                return Fail(report, "its sections state more than the file holds");
            count += s.recordCount;
            firstRecord += s.recordCount;
            firstString += s.stringTableSize;
            out.push_back(section);
        }
        // The header and its sections state the same records (every 12.1.7 table and every deployed one does).
        if (count != header.recordCount)
        {
            std::snprintf(report.why, sizeof report.why, "its header states %u records, its sections %llu", header.recordCount,
                          static_cast<unsigned long long>(count));
            return false;
        }
        report.sections = static_cast<uint32_t>(out.size());
        return true;
    }

    /// The decoder's own reading of one record's needed fields.
    struct Decoder
    {
        const wdc5::Header& header;
        const wdc5::Metadata& meta;
        const std::vector<Section>& sections;
        const TableBinding& binding;
        std::vector<uint8_t> needed;   // per physical field
        uint64_t recordBlob = 0;       // every section's records, which string positions count past

        bool Field(const Section& s, uint32_t r, uint32_t id, size_t field, uint32_t* values) const
        {
            BitReader bits(s.records + size_t(r) * header.recordSize, header.recordSize);
            if (!bits.SeekBit(meta.columns[field].recordOffsetBits))
                return false;
            // A pallet-array column holds as many elements as its file says: one layout hash comes with narrower
            // arrays from a writer that keeps fewer (a reduced export), or wider from a later patch. The elements
            // the file lacks read 0; the ones the binding never takes are decoded and dropped.
            const uint16_t shape = binding.shapes[field];
            const uint16_t elements = wdc5::ColumnElements(meta.columns[field], shape);
            if (elements > kMaxElements || !wdc5::DecodeField(bits, id, meta, field, elements, values, nullptr))
                return false;
            for (uint16_t e = elements; e < shape; ++e)
                values[e] = 0;
            return true;
        }

        /// A string field's text in the file's string blocks: "" for none, null when it points outside.
        const char* String(const Section& s, uint32_t r, size_t field, uint16_t element, uint32_t distance) const
        {
            if (!distance)
                return "";
            const uint64_t at = uint64_t(s.firstRecord + r) * header.recordSize + meta.fields[field].offset +
                                element * 4u + distance;
            if (at < recordBlob)
                return nullptr;
            const uint64_t inStrings = at - recordBlob;
            for (const Section& owner : sections)
                if (inStrings >= owner.firstString && inStrings < uint64_t(owner.firstString) + owner.stringBytes)
                {
                    const char* text = owner.strings + (inStrings - owner.firstString);
                    const size_t room = size_t(owner.strings + owner.stringBytes - text);
                    return std::memchr(text, 0, room) ? text : nullptr;
                }
            return nullptr;
        }
    };

    inline uint32_t Widen(uint32_t raw, tables::Cast cast)
    {
        switch (cast)
        {
            case tables::Cast::Sign8: return uint32_t(int32_t(int8_t(raw & 0xFF)));
            case tables::Cast::Sign16: return uint32_t(int32_t(int16_t(raw & 0xFFFF)));
            case tables::Cast::Unsigned8: return raw & 0xFF;
            case tables::Cast::Unsigned16: return raw & 0xFFFF;
            case tables::Cast::Copy: break;
        }
        return raw;
    }
}
