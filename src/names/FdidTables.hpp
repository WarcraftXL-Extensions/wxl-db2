// SPDX-License-Identifier: GPL-3.0-or-later
// The FileDataID -> path tables (WDC1: one inline id and one string offset per record), kept as read.

#pragma once

#include "wxl-formats/Memory.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2::names
{
    /// What adding a table did.
    enum class TableAdded
    {
        Added,
        Known,   ///< the same source is already kept
        Full,    ///< no room for another table
        Refused, ///< not a table of this shape (`reason` says why)
    };

    struct TableInfo
    {
        uint32_t rows = 0;
        uint64_t keptBytes = 0;
        uint32_t replaced = 0; ///< ids an earlier table named otherwise: the new table's name wins
        std::string reason;
    };

    /// Lookups by id across tables, the latest table added naming an id winning. Each table is its file's bytes as
    /// read, the records sorted by id in place (an unsorted table gets one index of positions): no per-row
    /// allocation, Name() allocates nothing. Paths are given with '\' separators (a '/' in the table is turned
    /// into '\' in the kept bytes).
    class FdidTables
    {
    public:
        static constexpr uint32_t kTables = 16;

        explicit FdidTables(wxl::mem::Account& account) : m_account(account) {}
        ~FdidTables() { Clear(); }
        FdidTables(const FdidTables&) = delete;
        FdidTables& operator=(const FdidTables&) = delete;

        /// Keeps a table from its file's bytes (taken). `source` names it for Has().
        TableAdded Add(const char* source, std::vector<uint8_t>&& bytes, TableInfo& info);

        bool Has(const char* source) const;

        /// The path of an id, or null when no table names it.
        const char* Name(uint32_t id) const;

        /// Calls fn(id, path) for every row, the latest table first (an id named twice comes twice).
        template <class F>
        void ForEachName(F&& fn) const
        {
            for (uint32_t t = m_count; t-- > 0;)
            {
                const Table& table = m_tables[t];
                for (uint32_t i = 0; i < table.rows; ++i)
                {
                    const uint32_t r = table.order.empty() ? i : table.order[i];
                    fn(table.IdAt(r), table.PathAt(r));
                }
            }
        }

        uint32_t Tables() const { return m_count; }
        uint64_t Rows() const;
        uint64_t Bytes() const;

        void Clear();

    private:
        struct Table
        {
            std::string source;
            std::vector<uint8_t> bytes;
            uint32_t rows = 0;
            uint32_t records = 0;        ///< offset of the records
            uint32_t strings = 0;        ///< offset of the string block
            uint32_t stringsSize = 0;
            std::vector<uint32_t> order; ///< record numbers by id, empty when the records are sorted

            uint32_t IdAt(uint32_t r) const;
            uint32_t OffsetAt(uint32_t r) const;
            const char* PathAt(uint32_t r) const;
            const char* Find(uint32_t id) const;
        };

        wxl::mem::Account& m_account;
        Table m_tables[kTables];
        uint32_t m_count = 0;
    };
}
