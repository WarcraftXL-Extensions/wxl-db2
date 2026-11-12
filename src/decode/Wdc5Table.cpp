// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 decoding: header checks, then each section's records, relationships and copies, packed flat.

#include "Wdc5Table.hpp"

#include "Fail.hpp"
#include "Wdc5Columns.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <limits>
#include <string_view>
#include <unordered_map>

namespace wxl_db2::wdc5
{
    namespace
    {
        bool g_fieldOffsets = true;
    }

    void ReadFieldsAtTheirOffsets(bool on) { g_fieldOffsets = on; }

    namespace
    {
        constexpr uint32_t kIdBytes = 4;
        constexpr uint32_t kStringBytes = 4; // a string field is an uncompressed 32-bit distance

        bool CheckHeader(const Header& header, size_t shapeCount, uint32_t expectedLayoutHash, std::string* error)
        {
            if (header.magic != kMagic) return Fail(error, "WDC5: invalid magic");
            if (expectedLayoutHash && header.layoutHash != expectedLayoutHash)
                return Fail(error, "WDC5: layout hash does not match the compiled schema");
            if (header.fieldCount == 0 || shapeCount != header.fieldCount)
                return Fail(error, "WDC5: physical field count does not match the compiled schema");
            if (header.sectionCount == 0 && header.recordCount != 0)
                return Fail(error, "WDC5: records exist but the section table is empty");
            return true;
        }

        constexpr uint32_t kOffsetMapEntryBytes = 6; // uint32 offset, uint16 size
        constexpr uint32_t kCopyEntryBytes = 8;      // destination id, source id

        /// A sparse section (wowdev DB2.md, WDC5 section: variable records, then id list, copy table, offset map,
        /// relationship map and the offset map's id list) lies in the file: its records between its offset and
        /// offset_records_end, its blocks after them, one offset map entry and one id per record, no string block (its
        /// strings are inline). The 7 sparse tables of 12.1.7 end each section exactly where the next begins.
        bool CheckSparseSection(const SectionHeader& section, size_t size, std::string* error)
        {
            if (section.stringTableSize != 0) return Fail(error, "WDC5: a sparse section has a string block");
            if (section.offsetRecordsEnd < section.fileOffset || section.offsetRecordsEnd > size)
                return Fail(error, "WDC5: a sparse section's records end outside the file");
            if (section.offsetMapIdCount != section.recordCount)
                return Fail(error, "WDC5: a sparse section's offset map does not list one entry a record");
            const uint64_t blocks = uint64_t{section.idListSize} + uint64_t{section.copyTableCount} * kCopyEntryBytes +
                                    uint64_t{section.offsetMapIdCount} * (kOffsetMapEntryBytes + kIdBytes) +
                                    section.relationshipDataSize;
            if (blocks > size - section.offsetRecordsEnd) return Fail(error, "WDC5: truncated sparse section");
            return true;
        }

        /// Each section's records, strings and id list lie in the file, the sections together state no more of them
        /// than it holds (sections never share bytes) and as many records as the header: only then do those counts
        /// size the table. `strings` is the sections' string bytes. A header or a section stating more than the
        /// file's bytes back would otherwise reserve by that count (std::length_error, std::bad_alloc) before any
        /// block is read. The 1 165 WDC5 tables of 12.1.7 and the deployed ones all agree with their sections.
        bool CheckSections(const Header& header, const Metadata& meta, size_t size, uint64_t& strings, std::string* error)
        {
            uint64_t records = 0, recordBytes = 0, idBytes = 0;
            const bool sparse = (header.flags & kFlagSparse) != 0;
            for (const SectionHeader& section : meta.sections)
            {
                if (section.fileOffset > size) return Fail(error, "WDC5: section offset is outside the file");
                if (sparse)
                {
                    // The offset map entries (6 bytes each, in the file) back the record count.
                    if (!CheckSparseSection(section, size, error)) return false;
                    recordBytes += section.offsetRecordsEnd - section.fileOffset;
                    idBytes += section.idListSize;
                    records += section.recordCount;
                    continue;
                }
                const uint64_t room = size - section.fileOffset;
                const uint64_t bytes = uint64_t{section.recordCount} * header.recordSize;
                if (bytes > (std::numeric_limits<size_t>::max)()) return Fail(error, "WDC5: record byte count overflow");
                if (bytes > room) return Fail(error, "WDC5: truncated record block");
                if (section.stringTableSize > room - bytes) return Fail(error, "WDC5: truncated record/string block");
                if (section.idListSize > room - bytes - section.stringTableSize) return Fail(error, "WDC5: truncated id list");
                // A record of no bytes is backed by its id alone.
                if (header.recordSize == 0 && section.recordCount > section.idListSize / kIdBytes)
                    return Fail(error, "WDC5: records of no bytes without an id each");
                recordBytes += bytes;
                idBytes += section.idListSize;
                records += section.recordCount;
                strings += section.stringTableSize;
            }
            if (recordBytes > size || strings > size || idBytes > size)
                return Fail(error, "WDC5: the sections state more records or strings than the file holds");
            if (records != header.recordCount)
                return Fail(error, "WDC5: the header states " + std::to_string(header.recordCount) + " records, its sections " +
                                       std::to_string(records));
            return true;
        }

        using CopyList = std::vector<std::pair<uint32_t, uint32_t>>; // destination id, source id

        bool ReadCopies(ByteCursor& cursor, uint32_t count, CopyList& copies, std::string* error)
        {
            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t destination = 0, source = 0;
                if (!cursor.Read(destination) || !cursor.Read(source)) return Fail(error, "WDC5: truncated copy table");
                if (destination != source) copies.emplace_back(destination, source);
            }
            return true;
        }

        /// One section's blocks, read in file order.
        struct SectionData
        {
            const uint8_t* records = nullptr;
            const char* strings = nullptr; // the section's string block, right after its records
            std::vector<uint32_t> ids;
            std::unordered_map<uint32_t, uint32_t> parentByKey; // record index or row id -> parent id
        };

        bool ReadRelationships(ByteCursor& cursor, uint32_t blockSize, SectionData& out, std::string* error)
        {
            const size_t start = cursor.Position();
            uint32_t count = 0, minId = 0, maxId = 0;
            if (!cursor.Read(count) || !cursor.Read(minId) || !cursor.Read(maxId))
                return Fail(error, "WDC5: truncated relationship header");
            for (uint32_t i = 0; i < count; ++i)
            {
                ReferenceEntry entry{};
                if (!cursor.Read(entry)) return Fail(error, "WDC5: truncated relationship data");
                out.parentByKey[entry.index] = entry.id;
            }
            const size_t consumed = cursor.Position() - start;
            if (consumed > blockSize || !cursor.Skip(blockSize - consumed))
                return Fail(error, "WDC5: malformed relationship-data size");
            return true;
        }

        bool ReadSection(ByteCursor& cursor, const Header& header, const SectionHeader& section, SectionData& out,
                         CopyList& copies, std::string* error)
        {
            if (!cursor.Seek(section.fileOffset)) return Fail(error, "WDC5: section offset is outside the file");
            const size_t recordBytes = static_cast<size_t>(section.recordCount) * header.recordSize;
            if (header.recordSize && recordBytes / header.recordSize != section.recordCount)
                return Fail(error, "WDC5: record byte count overflow");
            if (cursor.Position() > cursor.Size() || recordBytes > cursor.Size() - cursor.Position())
                return Fail(error, "WDC5: truncated record block");
            out.records = cursor.Data() + cursor.Position();
            if (!cursor.Skip(recordBytes)) return Fail(error, "WDC5: truncated record/string block");
            out.strings = reinterpret_cast<const char*>(cursor.Data() + cursor.Position());
            if (!cursor.Skip(section.stringTableSize)) return Fail(error, "WDC5: truncated record/string block");

            if (section.idListSize % kIdBytes != 0 || !cursor.ReadArray(out.ids, section.idListSize / kIdBytes))
                return Fail(error, "WDC5: truncated id list");
            if (!out.ids.empty() && out.ids.size() != section.recordCount)
                return Fail(error, "WDC5: id-list length does not match section records");

            if (!ReadCopies(cursor, section.copyTableCount, copies, error)) return false;

            if (section.offsetMapIdCount != 0)
                return Fail(error, "WDC5: unexpected offset map in a non-sparse retail table");
            return !section.relationshipDataSize ||
                   ReadRelationships(cursor, section.relationshipDataSize, out, error);
        }

        /// One record of a sparse section: where it starts in the file and its bytes, 0 when the id has no record.
        struct SparseEntry
        {
            uint32_t offset = 0;
            uint16_t size = 0;
        };

        /// A sparse section's blocks after its records, in file order (wowdev DB2.md, WDC3 to WDC5 section): the id
        /// list, the copy table, the offset map, then the relationship map and the offset map's id list, those two the
        /// other way round under flag 0x02 (wowdev DB2.md, WDC4; 12.1.7's CollectableSource*Sparse). The ids are the id
        /// list's, else the offset map's; both, they must agree (they do in the 7 sparse tables of 12.1.7).
        bool ReadSparseSection(ByteCursor& cursor, const Header& header, const SectionHeader& section, SectionData& out,
                               std::vector<SparseEntry>& entries, CopyList& copies, std::string* error)
        {
            if (!cursor.Seek(section.offsetRecordsEnd)) return Fail(error, "WDC5: a sparse section's records end outside the file");
            if (section.idListSize % kIdBytes != 0 || !cursor.ReadArray(out.ids, section.idListSize / kIdBytes))
                return Fail(error, "WDC5: truncated id list");
            if (!out.ids.empty() && out.ids.size() != section.recordCount)
                return Fail(error, "WDC5: id-list length does not match section records");
            if (!ReadCopies(cursor, section.copyTableCount, copies, error)) return false;

            entries.resize(section.offsetMapIdCount);
            for (SparseEntry& entry : entries)
                if (!cursor.Read(entry.offset) || !cursor.Read(entry.size)) return Fail(error, "WDC5: truncated offset map");

            std::vector<uint32_t> mapIds;
            const bool idsFirst = (header.flags & kFlagSecondaryKey) != 0;
            if (idsFirst && !cursor.ReadArray(mapIds, section.offsetMapIdCount))
                return Fail(error, "WDC5: truncated offset map ids");
            if (section.relationshipDataSize && !ReadRelationships(cursor, section.relationshipDataSize, out, error))
                return false;
            if (!idsFirst && !cursor.ReadArray(mapIds, section.offsetMapIdCount))
                return Fail(error, "WDC5: truncated offset map ids");

            if (out.ids.empty()) out.ids = std::move(mapIds);
            else if (out.ids != mapIds) return Fail(error, "WDC5: a sparse section's id list and offset map ids differ");
            return true;
        }

        /// The bytes of each element of a sparse field: an integer's width from the field structure ((32 - bits) / 8,
        /// as TrinityCore's DB2FileLoaderSparseImpl::GetFieldSize); a string runs up to its NUL instead.
        bool SparseWidth(const FieldMeta& field, const ColumnMeta& column, size_t index, uint32_t& bytes, std::string* error)
        {
            if (static_cast<Compression>(column.compression) != Compression::None)
                return Fail(error, "WDC5: sparse field " + std::to_string(index) + " is compressed");
            const int32_t width = 32 - field.bits;
            if (width <= 0 || width > 32 || width % 8 != 0)
                return Fail(error, "WDC5: sparse field " + std::to_string(index) + " is " + std::to_string(width) + " bits wide");
            bytes = static_cast<uint32_t>(width) / 8;
            return true;
        }
    }

    bool Table::Load(const void* bytes, size_t size, const std::vector<FieldShape>& shapes,
                     uint32_t expectedLayoutHash, std::string* error)
    {
        // Memory running out while decoding refuses the table as a damaged file does: nothing is thrown at the caller.
        try
        {
            return Decode(bytes, size, shapes, expectedLayoutHash, error);
        }
        catch (const std::exception&)
        {
            *this = Table{};
            try
            {
                Fail(error, "WDC5: not enough memory to decode the table");
            }
            catch (...)
            {
            }
            return false;
        }
    }

    bool Table::Decode(const void* bytes, size_t size, const std::vector<FieldShape>& shapes,
                       uint32_t expectedLayoutHash, std::string* error)
    {
        *this = Table{};
        if (error) error->clear();
        if (!bytes || size < sizeof(Header)) return Fail(error, "WDC5: file is smaller than its header");

        ByteCursor cursor(static_cast<const uint8_t*>(bytes), size);
        Header header{};
        if (!cursor.Read(header)) return Fail(error, "WDC5: invalid magic");
        if (!CheckHeader(header, shapes.size(), expectedLayoutHash, error)) return false;

        m_fieldOffsets.resize(header.fieldCount + 1);
        for (size_t i = 0; i < header.fieldCount; ++i)
            m_fieldOffsets[i + 1] = m_fieldOffsets[i] + std::max<uint16_t>(1, shapes[i].elements);
        m_layoutHash = header.layoutHash;
        m_tableHash = header.tableHash;
        m_recordSize = header.recordSize;

        Metadata meta;
        if (!ReadMetadata(cursor, header, meta, error)) return false;
        ReadStringShapes(meta, header.fieldCount);

        const bool inlineId = (header.flags & kFlagNonInlineId) == 0;
        const bool keyedById = (header.flags & kFlagSecondaryKey) != 0;
        const size_t columns = m_fieldOffsets.back();
        uint64_t stringBytes = 0;
        if (!CheckSections(header, meta, size, stringBytes, error)) return false;
        // The header's count is now the sections', which the file's bytes back.
        if (uint64_t{header.recordCount} * columns > (std::numeric_limits<size_t>::max)() / sizeof(uint32_t))
            return Fail(error, "WDC5: more values than memory can hold");
        if ((header.flags & kFlagSparse) != 0)
        {
            CopyList copies;
            return DecodeSparse(cursor, header, meta, shapes, copies, error);
        }
        m_rows.reserve(header.recordCount);
        m_strings.reserve(static_cast<size_t>(stringBytes) + 1);
        std::vector<uint32_t> wide; // every record's values at 4 bytes: packed narrower once all are known
        wide.reserve(static_cast<size_t>(header.recordCount) * columns);
        CopyList copies;
        for (const SectionHeader& section : meta.sections)
        {
            SectionData data;
            if (!ReadSection(cursor, header, section, data, copies, error)) return false;
            m_strings.insert(m_strings.end(), data.strings, data.strings + section.stringTableSize);

            for (uint32_t i = 0; i < section.recordCount; ++i)
            {
                Row row;
                row.record = static_cast<uint32_t>(m_rows.size());
                const size_t base = wide.size();
                wide.resize(base + columns);
                BitReader bits(data.records + static_cast<size_t>(i) * header.recordSize, header.recordSize);

                if (!inlineId)
                {
                    if (data.ids.empty()) return Fail(error, "WDC5: non-inline ID table has no id list");
                    row.id = data.ids[i];
                }

                for (size_t field = 0; field < header.fieldCount; ++field)
                {
                    const uint16_t elements = ColumnElements(meta.columns[field], shapes[field].elements);
                    // The declared shape and the file's pallet width must describe the same array.
                    if (m_fieldOffsets[field + 1] - m_fieldOffsets[field] != elements)
                        return Fail(error, "WDC5: pallet cardinality does not match the compiled schema");
                    uint32_t* values = wide.data() + base + m_fieldOffsets[field];
                    // Each field from its own bit offset: a record may leave bits between fields (an uncompressed
                    // field starts on a byte, e.g. CreatureModelData's CollisionWidth at bit 248 after SizeClass ends at 244).
                    if (g_fieldOffsets && !bits.SeekBit(meta.columns[field].recordOffsetBits))
                        return Fail(error, "WDC5: a field's offset is past its record");
                    if (!DecodeField(bits, row.id, meta, field, elements, values, error)) return false;
                    if (inlineId && field == header.idIndex) row.id = elements == 0 ? 0 : values[0];
                }

                const auto parent = data.parentByKey.find(keyedById ? row.id : i);
                if (parent != data.parentByKey.end()) row.parentId = parent->second;
                m_rows.push_back(row);
            }
        }

        m_recordCount = static_cast<uint32_t>(m_rows.size());
        m_recordBytes = static_cast<uint64_t>(m_recordCount) * m_recordSize;
        m_strings.push_back('\0'); // a damaged last string still ends inside the table
        m_strings.shrink_to_fit();
        Pack(wide);
        AppendCopies(copies);
        BuildIndex();
        return true;
    }

    // A sparse table's records one by one through each section's offset map. Each field from the one before, element
    // by element (TrinityCore DB2FileLoaderSparseImpl::CalculateAndStoreFieldOffsets): an integer its bytes, a string
    // up to and with its NUL. A record ends padded to 4 bytes: in the 7 sparse tables of 12.1.7, every record's size is
    // its fields' bytes rounded up to 4, zero bytes after them. Fewer than 4 bytes may be left, no more (a string field
    // left undeclared reads as 4 bytes and leaves the rest of its text). Sections under an encryption key are left out,
    // their rows and copies absent (TrinityCore IsKnownTactId: no key is known here; their records are zero in 12.1.7).
    bool Table::DecodeSparse(ByteCursor& cursor, const Header& header, const Metadata& meta,
                             const std::vector<FieldShape>& shapes, CopyList& copies, std::string* error)
    {
        constexpr uint32_t kPadding = 4;
        m_sparse = true;
        const bool inlineId = (header.flags & kFlagNonInlineId) == 0;
        const bool keyedById = (header.flags & kFlagSecondaryKey) != 0;
        const size_t columns = m_fieldOffsets.back();

        // Each field's element width, and its declared elements against the file's fixed layout: there a string counts
        // as a 32-bit field, and a field ends where the next begins (the last one inside record_size).
        std::vector<uint32_t> widths(header.fieldCount);
        for (size_t f = 0; f < header.fieldCount; ++f)
        {
            if (!SparseWidth(meta.fields[f], meta.columns[f], f, widths[f], error)) return false;
            if (shapes[f].string && widths[f] != kStringBytes)
                return Fail(error, "WDC5: sparse field " + std::to_string(f) + " is declared a string but is not 32 bits wide");
            const uint64_t fixed = uint64_t{m_fieldOffsets[f + 1] - m_fieldOffsets[f]} * widths[f];
            const uint32_t begin = meta.fields[f].offset;
            const uint32_t end = f + 1 < header.fieldCount ? meta.fields[f + 1].offset : header.recordSize;
            if (end < begin || (f + 1 < header.fieldCount ? fixed != end - begin : fixed > end - begin))
                return Fail(error, "WDC5: sparse field " + std::to_string(f) + "'s declared elements do not match the file");
            m_stringOffsets[f] = shapes[f].string ? 0 : kNotString;
        }
        if (inlineId && (header.idIndex >= header.fieldCount || shapes[header.idIndex].string))
            return Fail(error, "WDC5: a sparse table's id field is missing or a string");

        uint64_t recordBytes = 0;
        for (const SectionHeader& section : meta.sections)
            if (section.tactKeyLookup == 0) recordBytes += section.offsetRecordsEnd - section.fileOffset;
        m_rows.reserve(header.recordCount);
        m_strings.reserve(static_cast<size_t>(recordBytes) + 1);
        m_strings.push_back('\0'); // "" at 0
        std::unordered_map<std::string_view, uint32_t> interned; // views into the file, each distinct string once
        std::vector<uint32_t> wide;
        wide.reserve(static_cast<size_t>(header.recordCount) * columns);

        const uint8_t* file = cursor.Data();
        std::vector<SparseEntry> entries;
        for (const SectionHeader& section : meta.sections)
        {
            if (section.tactKeyLookup != 0)
            {
                ++m_skippedSections;
                continue;
            }
            SectionData data;
            if (!ReadSparseSection(cursor, header, section, data, entries, copies, error)) return false;
            if (!inlineId && data.ids.size() != entries.size()) return Fail(error, "WDC5: non-inline ID table has no id list");

            for (uint32_t i = 0; i < entries.size(); ++i)
            {
                const SparseEntry entry = entries[i];
                if (entry.size == 0) continue; // an id without a record
                if (entry.offset < section.fileOffset || entry.offset > section.offsetRecordsEnd ||
                    entry.size > section.offsetRecordsEnd - entry.offset)
                    return Fail(error, "WDC5: a sparse record lies outside its section");
                const uint8_t* at = file + entry.offset;
                const uint8_t* const end = at + entry.size;

                Row row;
                row.record = static_cast<uint32_t>(m_rows.size());
                const size_t base = wide.size();
                wide.resize(base + columns);
                if (!inlineId) row.id = data.ids[i];
                for (size_t field = 0; field < header.fieldCount; ++field)
                {
                    uint32_t* values = wide.data() + base + m_fieldOffsets[field];
                    const size_t elements = m_fieldOffsets[field + 1] - m_fieldOffsets[field];
                    for (size_t element = 0; element < elements; ++element)
                    {
                        if (shapes[field].string)
                        {
                            const void* nul = std::memchr(at, 0, static_cast<size_t>(end - at));
                            if (!nul)
                                return Fail(error, "WDC5: a sparse record's string runs past its end (field " +
                                                       std::to_string(field) + ")");
                            const std::string_view text(reinterpret_cast<const char*>(at),
                                                        static_cast<size_t>(static_cast<const uint8_t*>(nul) - at));
                            at = static_cast<const uint8_t*>(nul) + 1;
                            if (text.empty()) continue; // values[element] stays 0: ""
                            const auto [it, added] = interned.try_emplace(text, static_cast<uint32_t>(m_strings.size()));
                            if (added)
                            {
                                m_strings.insert(m_strings.end(), text.begin(), text.end());
                                m_strings.push_back('\0');
                            }
                            values[element] = it->second;
                            continue;
                        }
                        if (static_cast<size_t>(end - at) < widths[field])
                            return Fail(error, "WDC5: a sparse record is shorter than its fields (field " +
                                                   std::to_string(field) + ")");
                        uint32_t value = 0;
                        std::memcpy(&value, at, widths[field]); // little-endian: the low bytes
                        at += widths[field];
                        values[element] = value;
                    }
                    if (inlineId && field == header.idIndex) row.id = elements == 0 ? 0 : values[0];
                }
                if (static_cast<size_t>(end - at) >= kPadding)
                    return Fail(error, "WDC5: a sparse record is longer than its fields (a string field not declared?)");

                const auto parent = data.parentByKey.find(keyedById ? row.id : i);
                if (parent != data.parentByKey.end()) row.parentId = parent->second;
                m_rows.push_back(row);
            }
        }

        m_recordCount = static_cast<uint32_t>(m_rows.size());
        m_recordBytes = 0;
        m_strings.shrink_to_fit();
        Pack(wide);
        AppendCopies(copies);
        BuildIndex();
        return true;
    }

    bool Table::DiscoverShapes(const void* bytes, size_t size, std::vector<FieldShape>& shapes, std::string* error)
    {
        shapes.clear();
        if (!bytes || size < sizeof(Header)) return Fail(error, "WDC5: file is smaller than its header");
        ByteCursor cursor(static_cast<const uint8_t*>(bytes), size);
        Header header{};
        if (!cursor.Read(header) || header.magic != kMagic) return Fail(error, "WDC5: invalid magic");
        Metadata meta;
        if (!ReadMetadata(cursor, header, meta, error)) return false;
        for (size_t i = 0; i < header.fieldCount; ++i)
        {
            uint32_t elements = 1;
            const auto kind = static_cast<Compression>(meta.columns[i].compression);
            const int32_t width = 32 - meta.fields[i].bits;
            if (kind == Compression::PalletArray) elements = meta.columns[i].value3;
            else if (kind == Compression::None && width > 0 && (header.flags & kFlagSparse) != 0 && i + 1 == header.fieldCount)
            {
                // A sparse table's last field: as many elements as fill record_size once rounded up to 4 bytes. Right for
                // the 4 sparse tables of 12.1.7 without strings (record_size is their fixed layout rounded up to 4:
                // ConversationLine 23 -> 24, CollectableSourceQuestSparse's 3-float position); wrong for the 3 with
                // strings, whose record_size is no layout's (Spell.db2: 48 for 12 bytes), and which need their
                // declaration anyway.
                const uint32_t begin = meta.fields[i].offset, bytes = static_cast<uint32_t>(width) / 8;
                elements = 1;
                while (bytes && ((begin + elements * bytes + 3u) & ~3u) < header.recordSize) ++elements;
            }
            else if (kind == Compression::None && width > 0)
            {
                const uint32_t begin = meta.fields[i].offset;
                const uint32_t end = i + 1 < header.fieldCount ? meta.fields[i + 1].offset : header.recordSize;
                if (end > begin) elements = std::max<uint32_t>(1, (end - begin) * 8 / static_cast<uint32_t>(width));
            }
            shapes.push_back({static_cast<uint16_t>(elements)});
        }
        return true;
    }

    // The narrowest width per column that keeps every value (0 when it is always 0), then one block of records.
    void Table::Pack(const std::vector<uint32_t>& wide)
    {
        const size_t columns = m_fieldOffsets.back();
        std::vector<uint32_t> bits(columns, 0); // every value of a column OR-ed: only its magnitude matters
        for (size_t record = 0; record < m_recordCount; ++record)
            for (size_t c = 0; c < columns; ++c) bits[c] |= wide[record * columns + c];

        m_columnOffset.resize(columns);
        m_columnWidth.resize(columns);
        m_stride = 0;
        for (size_t c = 0; c < columns; ++c)
        {
            m_columnWidth[c] = bits[c] == 0 ? 0 : bits[c] <= 0xFFu ? 1 : bits[c] <= 0xFFFFu ? 2 : 4;
            m_columnOffset[c] = m_stride;
            m_stride += m_columnWidth[c];
        }
        m_data.resize(static_cast<size_t>(m_recordCount) * m_stride);
        for (size_t record = 0; record < m_recordCount; ++record)
            for (size_t c = 0; c < columns; ++c)
                if (m_columnWidth[c]) // little-endian: the low bytes are the value
                    std::memcpy(m_data.data() + record * m_stride + m_columnOffset[c], &wide[record * columns + c],
                                m_columnWidth[c]);
    }

    void Table::ReadStringShapes(const Metadata& meta, size_t fieldCount)
    {
        m_stringOffsets.assign(fieldCount, kNotString);
        for (size_t i = 0; i < fieldCount; ++i)
        {
            const bool uncompressed = static_cast<Compression>(meta.columns[i].compression) == Compression::None;
            const bool fullWidth = meta.fields[i].bits == 0; // bits stores 32 - the width
            if (uncompressed && fullWidth) m_stringOffsets[i] = meta.fields[i].offset;
        }
    }

    // Each copy is a row of its own that shares the first row carrying its source id (earlier copies included):
    // no values are duplicated. Copies resolve in destination order; a destination listed twice keeps its last source.
    void Table::AppendCopies(CopyList& copies)
    {
        if (copies.empty()) return;
        std::stable_sort(copies.begin(), copies.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        CopyList unique;
        for (const auto& copy : copies)
        {
            if (!unique.empty() && unique.back().first == copy.first) unique.back() = copy;
            else unique.push_back(copy);
        }
        std::unordered_map<uint32_t, size_t> firstById;
        firstById.reserve(m_rows.size() + unique.size());
        for (size_t i = 0; i < m_rows.size(); ++i) firstById.emplace(m_rows[i].id, i);

        m_rows.reserve(m_rows.size() + unique.size());
        for (const auto& [destination, source] : unique)
        {
            const auto it = firstById.find(source);
            if (it == firstById.end()) continue;
            Row copy = m_rows[it->second];
            copy.id = destination;
            firstById.emplace(destination, m_rows.size());
            m_rows.push_back(copy);
        }
        m_rows.shrink_to_fit();
    }

    // Dense when the ids are tight, else sorted ids with a binary search. A later row wins when ids repeat.
    void Table::BuildIndex()
    {
        m_dense = false;
        m_denseRows.clear();
        m_sortedIds.clear();
        m_sortedRows.clear();
        if (m_rows.empty()) return;
        const size_t count = m_rows.size();
        uint32_t lowest = m_rows[0].id, highest = m_rows[0].id;
        bool ascending = true;
        for (size_t i = 0; i < count; ++i)
        {
            lowest = std::min(lowest, m_rows[i].id);
            highest = std::max(highest, m_rows[i].id);
            if (i && m_rows[i].id <= m_rows[i - 1].id) ascending = false;
        }
        m_minId = lowest;
        const uint64_t span = static_cast<uint64_t>(highest) - lowest + 1; // 2^32 at most: never overflows
        if (span <= kDenseRatio * count)
        {
            m_dense = true;
            m_denseRows.assign(static_cast<size_t>(span), kNoRow);
            for (size_t i = 0; i < count; ++i) m_denseRows[m_rows[i].id - lowest] = static_cast<uint32_t>(i);
            return;
        }
        if (ascending)
        {
            m_sortedIds.reserve(count);
            for (const Row& row : m_rows) m_sortedIds.push_back(row.id);
            return;
        }
        std::vector<uint32_t> order(count);
        for (size_t i = 0; i < count; ++i) order[i] = static_cast<uint32_t>(i);
        std::sort(order.begin(), order.end(), [this](uint32_t a, uint32_t b) {
            return m_rows[a].id != m_rows[b].id ? m_rows[a].id < m_rows[b].id : a < b;
        });
        for (size_t i = 0; i < count; ++i)
        {
            if (i + 1 < count && m_rows[order[i]].id == m_rows[order[i + 1]].id) continue; // the last one stays
            m_sortedIds.push_back(m_rows[order[i]].id);
            m_sortedRows.push_back(order[i]);
        }
        m_sortedIds.shrink_to_fit();
        m_sortedRows.shrink_to_fit();
    }

    const Row* Table::Find(uint32_t id) const noexcept
    {
        if (m_dense)
        {
            if (id < m_minId || id - m_minId >= m_denseRows.size()) return nullptr;
            const uint32_t row = m_denseRows[id - m_minId];
            return row == kNoRow ? nullptr : &m_rows[row];
        }
        const auto it = std::lower_bound(m_sortedIds.begin(), m_sortedIds.end(), id);
        if (it == m_sortedIds.end() || *it != id) return nullptr;
        const size_t position = static_cast<size_t>(it - m_sortedIds.begin());
        return &m_rows[m_sortedRows.empty() ? position : m_sortedRows[position]];
    }

    uint32_t Table::ReadColumn(uint32_t record, size_t column) const noexcept
    {
        const uint32_t width = m_columnWidth[column];
        if (width == 0 || record >= m_recordCount) return 0;
        uint32_t value = 0;
        std::memcpy(&value, m_data.data() + static_cast<size_t>(record) * m_stride + m_columnOffset[column], width);
        return value;
    }

    Footprint Table::Measure() const noexcept
    {
        Footprint f;
        f.rows = m_rows.size();
        f.records = m_recordCount;
        f.rowBytes = m_rows.capacity() * sizeof(Row);
        f.valueBytes = m_data.capacity();
        f.stringBytes = m_strings.capacity();
        f.indexBytes = (m_denseRows.capacity() + m_sortedIds.capacity() + m_sortedRows.capacity()) * sizeof(uint32_t);
        f.metaBytes = m_fieldOffsets.capacity() * sizeof(size_t) + m_stringOffsets.capacity() * sizeof(uint32_t) +
                      m_columnOffset.capacity() * sizeof(uint32_t) + m_columnWidth.capacity();
        f.denseIndex = m_dense;
        f.stride = m_stride;
        return f;
    }

    uint32_t Table::Value(const Row& row, size_t field, size_t element) const noexcept
    {
        if (field + 1 >= m_fieldOffsets.size()) return 0;
        const size_t begin = m_fieldOffsets[field];
        const size_t end = m_fieldOffsets[field + 1];
        return element < end - begin ? ReadColumn(row.record, begin + element) : 0;
    }

    size_t Table::ElementCount(size_t field) const noexcept
    {
        return field + 1 < m_fieldOffsets.size() ? m_fieldOffsets[field + 1] - m_fieldOffsets[field] : 0;
    }

    // Records and string blocks read as one blob: every section's records, then every section's
    // strings. A string field holds the distance from its own position in that blob to the string.
    const char* Table::String(const Row& row, size_t field, size_t element) const noexcept
    {
        if (field >= m_stringOffsets.size() || m_stringOffsets[field] == kNotString || element >= ElementCount(field))
            return nullptr;
        if (m_sparse) // the value is the string's place in the blob
        {
            const uint32_t at = Value(row, field, element);
            return at < m_strings.size() ? m_strings.data() + at : nullptr;
        }
        const uint32_t distance = Value(row, field, element);
        if (distance == 0) return "";
        const uint64_t position = static_cast<uint64_t>(row.record) * m_recordSize + m_stringOffsets[field] +
                                  element * kStringBytes + distance;
        if (position < m_recordBytes || position - m_recordBytes >= m_strings.size()) return nullptr;
        return m_strings.data() + (position - m_recordBytes);
    }
}
