// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 decoding: header checks, then each section's records, relationships and copies, packed flat.

#include "Wdc5Table.hpp"

#include "Fail.hpp"
#include "Wdc5Columns.hpp"
#include "Wdc5Sections.hpp"

#include <algorithm>
#include <exception>
#include <limits>

namespace wxl_db2::wdc5
{
    using namespace detail;

    namespace
    {
        bool g_fieldOffsets = true;
    }

    void ReadFieldsAtTheirOffsets(bool on) { g_fieldOffsets = on; }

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
}
