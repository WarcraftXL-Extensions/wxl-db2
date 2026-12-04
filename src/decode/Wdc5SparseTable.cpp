// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 sparse decoding: a sparse table's records one by one through each section's offset map, strings inline.

#include "Wdc5Table.hpp"

#include "Fail.hpp"
#include "Wdc5Columns.hpp"
#include "Wdc5Sections.hpp"

#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wxl_db2::wdc5
{
    using namespace detail;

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
}
