// SPDX-License-Identifier: GPL-3.0-or-later
// A WDC1/2/3 table from the client's archives, read as fixed-size records keyed by id.

#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace wxl_db2
{
    /// Records as wdc123::Decode lays them out; Wdc123Table<Row> gives them a type.
    class Wdc123File
    {
    public:
        explicit Wdc123File(uint32_t rowSize) : m_rowSize(rowSize) {}

        /// Loads "DBFilesClient\<fileName>", a loose file first. Logs and returns false on any error.
        bool Load(const char* fileName);

        uint32_t RowCount() const { return static_cast<uint32_t>(m_ids.size()); }
        const void* RowById(int32_t id) const;
        const void* RowByIndex(uint32_t index) const;
        /// The string at a string-table offset; "" when out of range.
        const char* Str(uint32_t offset) const;

    private:
        bool LoadBytes(const uint8_t* data, uint32_t size, const char* nameForLog);

        uint32_t m_rowSize; // the decoded record size the row type expects
        bool m_loaded = false;
        std::vector<char> m_records;
        std::vector<int32_t> m_ids;
        std::vector<char> m_strings;
        std::unordered_map<int32_t, uint32_t> m_rowById;
    };

    /// A table whose decoded record is `Row`: the id first, then the fields in file order.
    template <typename Row>
    class Wdc123Table : public Wdc123File
    {
    public:
        Wdc123Table() : Wdc123File(sizeof(Row)) {}

        const Row* Find(int32_t id) const { return static_cast<const Row*>(RowById(id)); }
        const Row* At(uint32_t index) const { return static_cast<const Row*>(RowByIndex(index)); }
    };
}
