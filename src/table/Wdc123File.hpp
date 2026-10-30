// SPDX-License-Identifier: GPL-3.0-or-later
// A WDC1/2/3 table from the client's archives, read as fixed-size records keyed by id.

#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace wxl_db2
{
    /// Records as wdc123::Decode lays them out; Wdc123Table<Row> gives them a type.
    class Wdc123File
    {
    public:
        /// `stringSlots`: where the row's string fields sit (`offsetof(Row, name)`); it must outlive the table.
        Wdc123File(uint32_t rowSize, std::span<const uint32_t> stringSlots)
            : m_rowSize(rowSize), m_stringSlots(stringSlots) {}

        /// Loads "DBFilesClient\<fileName>", a loose file first. Logs and returns false on any error.
        bool Load(const char* fileName);

        uint32_t RowCount() const { return static_cast<uint32_t>(m_ids.size()); }
        const void* RowById(int32_t id) const;
        const void* RowByIndex(uint32_t index) const;
        /// The text of a string slot's value; "" when out of range.
        const char* Str(uint32_t offset) const;

    private:
        bool LoadBytes(const uint8_t* data, uint32_t size, const char* nameForLog);

        uint32_t m_rowSize; // the decoded record size the row type expects
        std::span<const uint32_t> m_stringSlots;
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
        explicit Wdc123Table(std::span<const uint32_t> stringSlots = {}) : Wdc123File(sizeof(Row), stringSlots) {}

        const Row* Find(int32_t id) const { return static_cast<const Row*>(RowById(id)); }
        const Row* At(uint32_t index) const { return static_cast<const Row*>(RowByIndex(index)); }
    };
}
