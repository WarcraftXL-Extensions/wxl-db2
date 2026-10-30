// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 decoding: header checks, then each section's records, relationships and copies.

#include "Wdc5Table.hpp"

#include "Fail.hpp"
#include "Wdc5Columns.hpp"

#include <algorithm>

namespace wxl_db2::wdc5
{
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
            if ((header.flags & kFlagSparse) != 0)
                return Fail(error, "WDC5: sparse tables are not supported by this compatibility layer");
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
                         std::unordered_map<uint32_t, uint32_t>& copies, std::string* error)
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

            for (uint32_t i = 0; i < section.copyTableCount; ++i)
            {
                uint32_t destination = 0, source = 0;
                if (!cursor.Read(destination) || !cursor.Read(source)) return Fail(error, "WDC5: truncated copy table");
                if (destination != source) copies[destination] = source;
            }

            if (section.offsetMapIdCount != 0)
                return Fail(error, "WDC5: unexpected offset map in a non-sparse retail table");
            return !section.relationshipDataSize ||
                   ReadRelationships(cursor, section.relationshipDataSize, out, error);
        }
    }

    bool Table::Load(const void* bytes, size_t size, const std::vector<FieldShape>& shapes,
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
        m_rows.reserve(header.recordCount);
        std::unordered_map<uint32_t, uint32_t> copies; // destination id -> source id
        for (const SectionHeader& section : meta.sections)
        {
            SectionData data;
            if (!ReadSection(cursor, header, section, data, copies, error)) return false;
            m_strings.insert(m_strings.end(), data.strings, data.strings + section.stringTableSize);

            for (uint32_t i = 0; i < section.recordCount; ++i)
            {
                Row row;
                row.record = static_cast<uint32_t>(m_rows.size());
                row.values.resize(m_fieldOffsets.back());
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
                    uint32_t* values = row.values.data() + m_fieldOffsets[field];
                    if (!DecodeField(bits, row.id, meta, field, elements, values, error)) return false;
                    if (inlineId && field == header.idIndex) row.id = elements == 0 ? 0 : values[0];
                }

                const auto parent = data.parentByKey.find(keyedById ? row.id : i);
                if (parent != data.parentByKey.end()) row.parentId = parent->second;
                m_rows.push_back(std::move(row));
            }
        }

        m_recordBytes = static_cast<uint64_t>(m_rows.size()) * m_recordSize;
        m_strings.push_back('\0'); // a damaged last string still ends inside the table
        AppendCopies(copies);
        BuildIndex();
        return true;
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

    // Each copy duplicates the first row carrying its source id, earlier copies included.
    void Table::AppendCopies(const std::unordered_map<uint32_t, uint32_t>& copies)
    {
        if (copies.empty()) return;
        std::unordered_map<uint32_t, size_t> firstById;
        firstById.reserve(m_rows.size() + copies.size());
        for (size_t i = 0; i < m_rows.size(); ++i) firstById.emplace(m_rows[i].id, i);

        for (const auto& [destination, source] : copies)
        {
            const auto it = firstById.find(source);
            if (it == firstById.end()) continue;
            Row copy = m_rows[it->second];
            copy.id = destination;
            firstById.emplace(destination, m_rows.size());
            m_rows.push_back(std::move(copy));
        }
    }

    void Table::BuildIndex()
    {
        m_byId.reserve(m_rows.size());
        for (size_t i = 0; i < m_rows.size(); ++i) m_byId[m_rows[i].id] = i;
    }

    const Row* Table::Find(uint32_t id) const noexcept
    {
        const auto it = m_byId.find(id);
        return it == m_byId.end() ? nullptr : &m_rows[it->second];
    }

    uint32_t Table::Value(const Row& row, size_t field, size_t element) const noexcept
    {
        if (field + 1 >= m_fieldOffsets.size()) return 0;
        const size_t begin = m_fieldOffsets[field];
        const size_t end = m_fieldOffsets[field + 1];
        return element < end - begin && begin + element < row.values.size() ? row.values[begin + element] : 0;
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
        const uint32_t distance = Value(row, field, element);
        if (distance == 0) return "";
        const uint64_t position = static_cast<uint64_t>(row.record) * m_recordSize + m_stringOffsets[field] +
                                  element * kStringBytes + distance;
        if (position < m_recordBytes || position - m_recordBytes >= m_strings.size()) return nullptr;
        return m_strings.data() + (position - m_recordBytes);
    }
}
