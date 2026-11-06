// SPDX-License-Identifier: GPL-3.0-or-later
// The FileDataID -> path tables (names/FdidTables.hpp).

#include "names/FdidTables.hpp"

#include <algorithm>
#include <cstring>

namespace wxl_db2::names
{
    namespace
    {
        constexpr uint32_t kHeader = 84;
        constexpr uint32_t kRecordSize = 8;

        uint32_t U32(const std::vector<uint8_t>& b, size_t at)
        {
            uint32_t v;
            std::memcpy(&v, b.data() + at, sizeof v);
            return v;
        }
        uint16_t U16(const std::vector<uint8_t>& b, size_t at)
        {
            uint16_t v;
            std::memcpy(&v, b.data() + at, sizeof v);
            return v;
        }

        bool SameSource(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }
    }

    uint32_t FdidTables::Table::IdAt(uint32_t r) const { return U32(bytes, records + size_t{r} * kRecordSize); }
    uint32_t FdidTables::Table::OffsetAt(uint32_t r) const { return U32(bytes, records + size_t{r} * kRecordSize + 4); }
    const char* FdidTables::Table::PathAt(uint32_t r) const
    {
        return reinterpret_cast<const char*>(bytes.data()) + strings + OffsetAt(r);
    }

    const char* FdidTables::Table::Find(uint32_t id) const
    {
        uint32_t lo = 0, hi = rows;
        while (lo < hi)
        {
            const uint32_t mid = lo + (hi - lo) / 2;
            const uint32_t r = order.empty() ? mid : order[mid];
            if (IdAt(r) < id)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo == rows)
            return nullptr;
        const uint32_t r = order.empty() ? lo : order[lo];
        return IdAt(r) == id ? PathAt(r) : nullptr;
    }

    TableAdded FdidTables::Add(const char* source, std::vector<uint8_t>&& bytes, TableInfo& info)
    {
        info = {};
        if (Has(source))
            return TableAdded::Known;
        if (m_count == kTables)
            return TableAdded::Full;
        const auto refuse = [&](const char* why) { return info.reason = why, TableAdded::Refused; };

        if (bytes.size() < kHeader)
            return refuse("smaller than a WDC1 header");
        if (U32(bytes, 0) != 0x31434457u)
            return refuse("not a WDC1 table (magic)");
        const uint32_t rows = U32(bytes, 4), fields = U32(bytes, 8), recordSize = U32(bytes, 12),
                       stringsSize = U32(bytes, 16), copySize = U32(bytes, 40);
        const uint16_t flags = U16(bytes, 44), idIndex = U16(bytes, 46);
        const uint32_t idListSize = U32(bytes, 64), infoSize = U32(bytes, 68);
        if (recordSize != kRecordSize || fields < 2 || fields > 64)
            return refuse("not an id + path offset table (record size or field count)");
        if (flags != 0 || idIndex != 0 || idListSize != 0 || copySize != 0)
            return refuse("records are not fixed-size with an inline id at field 0");
        const uint64_t records = kHeader + uint64_t{fields} * 4;
        const uint64_t strings = records + uint64_t{rows} * kRecordSize;
        if (strings + stringsSize + infoSize > bytes.size())
            return refuse("truncated (the sections run past the file)");
        if (stringsSize != 0 && bytes[strings + stringsSize - 1] != 0)
            return refuse("the string block does not end with a NUL");

        // Separators: '\' as the client spells paths.
        for (uint32_t i = 0; i < stringsSize; ++i)
            if (bytes[strings + i] == '/')
                bytes[strings + i] = '\\';

        Table table;
        table.rows = rows;
        table.records = static_cast<uint32_t>(records);
        table.strings = static_cast<uint32_t>(strings);
        table.stringsSize = stringsSize;
        table.bytes = std::move(bytes);
        bool sorted = true;
        for (uint32_t r = 0; r < rows; ++r)
        {
            if (table.OffsetAt(r) >= stringsSize)
                return refuse("a record's path offset is past the string block");
            if (r && table.IdAt(r - 1) > table.IdAt(r))
                sorted = false;
        }
        if (!sorted)
        {
            table.order.resize(rows);
            for (uint32_t r = 0; r < rows; ++r)
                table.order[r] = r;
            std::stable_sort(table.order.begin(), table.order.end(),
                             [&](uint32_t a, uint32_t b) { return table.IdAt(a) < table.IdAt(b); });
        }

        for (uint32_t r = 0; r < rows; ++r)
            if (const char* earlier = Name(table.IdAt(r)); earlier && std::strcmp(earlier, table.PathAt(r)) != 0)
                ++info.replaced;

        table.source = source;
        info.rows = rows;
        info.keptBytes = table.bytes.size() + table.order.size() * sizeof(uint32_t);
        m_account.Load(info.keptBytes, info.keptBytes);
        m_tables[m_count++] = std::move(table);
        return TableAdded::Added;
    }

    bool FdidTables::Has(const char* source) const
    {
        for (uint32_t i = 0; i < m_count; ++i)
            if (SameSource(m_tables[i].source, source))
                return true;
        return false;
    }

    const char* FdidTables::Name(uint32_t id) const
    {
        for (uint32_t t = m_count; t-- > 0;)
            if (const char* path = m_tables[t].Find(id))
                return path;
        return nullptr;
    }

    uint64_t FdidTables::Rows() const
    {
        uint64_t n = 0;
        for (uint32_t i = 0; i < m_count; ++i)
            n += m_tables[i].rows;
        return n;
    }

    uint64_t FdidTables::Bytes() const
    {
        uint64_t n = 0;
        for (uint32_t i = 0; i < m_count; ++i)
            n += m_tables[i].bytes.size() + m_tables[i].order.size() * sizeof(uint32_t);
        return n;
    }

    void FdidTables::Clear()
    {
        for (uint32_t i = 0; i < m_count; ++i)
        {
            m_account.Free(m_tables[i].bytes.size() + m_tables[i].order.size() * sizeof(uint32_t));
            m_tables[i] = {};
        }
        m_count = 0;
    }
}
