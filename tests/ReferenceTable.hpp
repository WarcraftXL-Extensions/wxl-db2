// SPDX-License-Identifier: GPL-3.0-or-later
// The table as it was stored before the flat layout: one vector of 4-byte values per row, a hash table of ids.
// Kept only so the tests can compare what the flat table reads back, row for row, and count what the old one cost.

#pragma once

#include "decode/ByteCursor.hpp"
#include "decode/Wdc5Columns.hpp"
#include "decode/Wdc5Table.hpp"

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace test
{
    struct ReferenceRow
    {
        uint32_t id = 0;
        uint32_t record = 0;
        std::vector<uint32_t> values; // every column at 4 bytes: one allocation per row
    };

    struct ReferenceTable
    {
        std::vector<ReferenceRow> rows;
        std::unordered_map<uint32_t, size_t> byId;
        std::vector<char> strings;
        std::vector<size_t> fieldOffsets;
        std::vector<uint32_t> stringOffsets; // per field: its byte offset when it can hold strings, else ~0
        uint32_t recordSize = 0;
        uint64_t recordBytes = 0;

        bool Load(const void* bytes, size_t size, const std::vector<wxl_db2::wdc5::FieldShape>& shapes)
        {
            using namespace wxl_db2;
            using namespace wxl_db2::wdc5;
            *this = ReferenceTable{};
            ByteCursor cursor(static_cast<const uint8_t*>(bytes), size);
            Header header{};
            if (!cursor.Read(header) || header.magic != kMagic || header.fieldCount != shapes.size()) return false;
            fieldOffsets.assign(header.fieldCount + 1, 0);
            for (size_t i = 0; i < header.fieldCount; ++i) fieldOffsets[i + 1] = fieldOffsets[i] + std::max<uint16_t>(1, shapes[i].elements);
            recordSize = header.recordSize;
            Metadata meta;
            if (!ReadMetadata(cursor, header, meta, nullptr)) return false;
            stringOffsets.assign(header.fieldCount, ~0u);
            for (size_t i = 0; i < header.fieldCount; ++i)
                if (static_cast<Compression>(meta.columns[i].compression) == Compression::None && meta.fields[i].bits == 0)
                    stringOffsets[i] = meta.fields[i].offset;

            const bool inlineId = (header.flags & kFlagNonInlineId) == 0;
            std::vector<std::pair<uint32_t, uint32_t>> copies;
            for (const SectionHeader& section : meta.sections)
            {
                if (!cursor.Seek(section.fileOffset)) return false;
                const uint8_t* records = cursor.Data() + cursor.Position();
                if (!cursor.Skip(static_cast<size_t>(section.recordCount) * header.recordSize)) return false;
                const char* text = reinterpret_cast<const char*>(cursor.Data() + cursor.Position());
                if (!cursor.Skip(section.stringTableSize)) return false;
                std::vector<uint32_t> ids;
                if (!cursor.ReadArray(ids, section.idListSize / 4)) return false;
                for (uint32_t i = 0; i < section.copyTableCount; ++i)
                {
                    uint32_t to = 0, from = 0;
                    if (!cursor.Read(to) || !cursor.Read(from)) return false;
                    if (to != from) copies.emplace_back(to, from);
                }
                strings.insert(strings.end(), text, text + section.stringTableSize);
                for (uint32_t i = 0; i < section.recordCount; ++i)
                {
                    ReferenceRow row;
                    row.record = static_cast<uint32_t>(rows.size());
                    row.values.resize(fieldOffsets.back());
                    BitReader bits(records + static_cast<size_t>(i) * header.recordSize, header.recordSize);
                    if (!inlineId) row.id = ids[i];
                    for (size_t f = 0; f < header.fieldCount; ++f)
                    {
                        const uint16_t n = ColumnElements(meta.columns[f], shapes[f].elements);
                        uint32_t* values = row.values.data() + fieldOffsets[f];
                        if (!DecodeField(bits, row.id, meta, f, n, values, nullptr)) return false;
                        if (inlineId && f == header.idIndex) row.id = values[0];
                    }
                    rows.push_back(std::move(row));
                }
            }
            recordBytes = static_cast<uint64_t>(rows.size()) * recordSize;
            strings.push_back('\0');

            std::stable_sort(copies.begin(), copies.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            std::unordered_map<uint32_t, size_t> first;
            for (size_t i = 0; i < rows.size(); ++i) first.emplace(rows[i].id, i);
            for (size_t k = 0; k < copies.size(); ++k)
            {
                if (k + 1 < copies.size() && copies[k + 1].first == copies[k].first) continue; // the last source wins
                const auto it = first.find(copies[k].second);
                if (it == first.end()) continue;
                ReferenceRow copy = rows[it->second];
                copy.id = copies[k].first;
                first.emplace(copy.id, rows.size());
                rows.push_back(std::move(copy));
            }
            for (size_t i = 0; i < rows.size(); ++i) byId[rows[i].id] = i;
            return true;
        }

        const ReferenceRow* Find(uint32_t id) const
        {
            const auto it = byId.find(id);
            return it == byId.end() ? nullptr : &rows[it->second];
        }

        /// The string a full-width field points at, as the decoder defines it (null when it cannot).
        const char* String(const ReferenceRow& row, size_t field, size_t element) const
        {
            if (field >= stringOffsets.size() || stringOffsets[field] == ~0u || element >= fieldOffsets[field + 1] - fieldOffsets[field])
                return nullptr;
            const uint32_t distance = row.values[fieldOffsets[field] + element];
            if (distance == 0) return "";
            const uint64_t position = static_cast<uint64_t>(row.record) * recordSize + stringOffsets[field] + element * 4ull + distance;
            if (position < recordBytes || position - recordBytes >= strings.size()) return nullptr;
            return strings.data() + (position - recordBytes);
        }
    };
}
