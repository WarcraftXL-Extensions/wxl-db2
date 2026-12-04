// SPDX-License-Identifier: GPL-3.0-or-later
// The retail DB2's rows decoded into the client's records: bound columns, ids, file names, strings and copies.

#include "tables/NativeLoad.hpp"
#include "tables/TableTexts.hpp"
#include "tables/Sections.hpp"

#include "decode/ByteCursor.hpp"
#include "decode/Wdc5Columns.hpp"
#include "decode/Wdc5Format.hpp"

#include <cstring>
#include <deque>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

namespace wxl_db2::tables::native
{
    using namespace sections;

    bool BuildRows(LoadState& state, std::deque<std::string>& texts, Built& built)
    {
        const TableBinding& binding = state.binding;
        const char* const file = state.file;
        const int32_t line = state.line;
        Report& report = state.report;
        uint8_t*& records = state.records;

        ByteCursor cursor(state.bytes, state.size);
        wdc5::Header header{};
        if (!cursor.Read(header) || header.magic != wdc5::kMagic)
            return Fail(report, "not a WDC5 file");
        report.layout = header.layoutHash;
        if (header.layoutHash != binding.layout)
            return Fail(report, "a layout the binding was not written for");
        if (header.fieldCount != binding.shapes.size() || (header.flags & wdc5::kFlagSparse))
            return Fail(report, "its fields are not the binding's (or the table is sparse)");
        wdc5::Metadata meta;
        if (!wdc5::ReadMetadata(cursor, header, meta, nullptr))
            return Fail(report, "its field metadata does not decode");
        std::vector<Section> sections;
        std::vector<Copy> copies;
        if (!ReadSections(cursor, header, meta, sections, copies, report))
            return false;
        // A section without an id list reads each row's id in the id column: one of the file's fields.
        for (const Section& s : sections)
            if (!s.skipped && s.count && !s.ids && header.idIndex >= header.fieldCount)
                return Fail(report, "its id column is not one of its fields");

        Decoder decoder{header, meta, sections, binding, std::vector<uint8_t>(header.fieldCount, 0)};
        for (const Section& s : sections)
            decoder.recordBlob += uint64_t(s.count) * header.recordSize;
        for (const Bound& b : binding.bound)
            if (b.kind != Kind::Id)
                decoder.needed[b.field] = 1;
        for (const Untranslated& u : binding.untranslated)
            decoder.needed[u.field] = 1;
        for (const wdc5::SectionHeader& s : meta.sections)
            report.sourceStringBytes += s.stringTableSize;

        uint64_t decoded = 0;
        for (const Section& s : sections)
            decoded += s.skipped ? 0 : s.count;
        std::unordered_map<uint32_t, uint32_t> firstById;   // a copy takes the first row of its source id
        // In 64 bits, then against what one block may hold: the sections' rows are backed by the file's bytes
        // (ReadSections), the client's records are wider than the file's.
        const uint64_t stated = decoded + copies.size();
        if (stated * binding.recordSize > (std::numeric_limits<size_t>::max)() / 2)
            return Fail(report, "more rows than one block of records can hold");
        const uint32_t rows = static_cast<uint32_t>(stated);
        built.rows = rows;
        if (!rows)
            return true;
        std::vector<uint8_t>& carried = built.carried;
        carried.assign(rows, 0);   // per row: which untranslated columns hold an id
        records = static_cast<uint8_t*>(Alloc(size_t(binding.recordSize) * rows, file, line));
        if (!records)
            return Fail(report, "no memory for the records");
        // The record's constructor writes nothing: what no column fills is zero.
        std::memset(records, 0, size_t(binding.recordSize) * rows);
        uint32_t values[kMaxElements];
        uint32_t row = 0;
        for (const Section& s : sections)
        {
            for (uint32_t r = 0; !s.skipped && r < s.count; ++r, ++row)
            {
                uint8_t* rec = records + size_t(row) * binding.recordSize;
                uint32_t id = s.ids ? s.ids[r] : 0;
                if (!s.ids && !decoder.Field(s, r, 0, header.idIndex, values))
                    return Fail(report, "a row's id does not decode");
                id = s.ids ? id : values[0];
                firstById.emplace(id, row);
                for (size_t field = 0; field < header.fieldCount; ++field)
                {
                    if (!decoder.needed[field])
                        continue;
                    if (!decoder.Field(s, r, id, field, values))
                        return Fail(report, "a bound column does not decode");
                    for (const Bound& b : binding.bound)
                    {
                        if (b.kind == Kind::Id || b.field != field)
                            continue;
                        const uint32_t raw = values[b.element];
                        if (b.kind == Kind::FileName)
                        {
                            const FileColumn& column = FileOf(binding, b.offset, static_cast<int16_t>(b.field));
                            // A column overriding an earlier one of the field: only where it names a file.
                            if (column.overrides && !raw)
                                continue;
                            bool named = false;
                            const char* text = FileNameOf(column, raw, texts, named);
                            report.unnamed += raw && !named;
                            if (column.overrides && !named)
                                continue;
                            std::memcpy(rec + b.offset, &text, sizeof text);
                        }
                        else if (b.kind == Kind::String)
                        {
                            const char* text = decoder.String(s, r, field, b.element, raw);
                            if (!text)
                                return Fail(report, "a string points outside the string blocks");
                            std::memcpy(rec + b.offset, &text, sizeof text);
                        }
                        else
                        {
                            const uint32_t v = Widen(raw, b.cast);
                            std::memcpy(rec + b.offset, &v, 4);
                        }
                    }
                    for (size_t u = 0; u < binding.untranslated.size() && u < 8; ++u)
                        if (binding.untranslated[u].field == field && values[0])
                            carried[row] |= uint8_t(1u << u);
                }
                for (const Bound& b : binding.bound)
                    if (b.kind == Kind::Id)
                        std::memcpy(rec + b.offset, &id, 4);
            }
        }
        // Copies in the file's order, each from the first row of its source id (earlier copies included).
        for (const Copy& c : copies)
        {
            const auto from = firstById.find(c.source);
            if (from == firstById.end())
                return Fail(report, "a copy names an id the table lacks");
            uint8_t* rec = records + size_t(row) * binding.recordSize;
            std::memcpy(rec, records + size_t(from->second) * binding.recordSize, binding.recordSize);
            for (const Bound& b : binding.bound)
                if (b.kind == Kind::Id)
                    std::memcpy(rec + b.offset, &c.destination, 4);
            carried[row] = carried[from->second];
            firstById.emplace(c.destination, row++);
        }
        report.copies = static_cast<uint32_t>(copies.size());
        return true;
    }
}
