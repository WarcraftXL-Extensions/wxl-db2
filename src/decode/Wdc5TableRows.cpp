// SPDX-License-Identifier: GPL-3.0-or-later
// A decoded WDC5 table's storage: packed values, copy rows, the id index, and the reading of values and strings.

#include "Wdc5Table.hpp"

#include "Wdc5Sections.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace wxl_db2::wdc5
{
    using namespace detail;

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
