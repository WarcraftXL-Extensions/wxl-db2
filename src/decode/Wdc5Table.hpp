// SPDX-License-Identifier: GPL-3.0-or-later
// A WDC5 table decoded into rows of 32-bit values, one run of values per field.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace wxl_db2::wdc5
{
    struct Metadata;

    /// What the caller knows of one physical field: how many elements it holds.
    struct FieldShape
    {
        uint16_t elements = 1;
    };

    struct Row
    {
        uint32_t id = 0;
        uint32_t parentId = 0; // from the relationship block, 0 when the row has none
        uint32_t record = 0;   // its record's index across every section: string offsets count from it
        // Every field's values in one allocation: item tables hold hundreds of thousands of rows.
        std::vector<uint32_t> values;
    };

    class Table
    {
    public:
        /// Decodes `bytes`; `shapes` must list every physical field. A non-zero `expectedLayoutHash`
        /// must match the file's. On failure `error` says why.
        bool Load(const void* bytes, size_t size, const std::vector<FieldShape>& shapes,
                  uint32_t expectedLayoutHash, std::string* error = nullptr);

        const Row* Find(uint32_t id) const noexcept;
        uint32_t Value(const Row& row, size_t field, size_t element = 0) const noexcept;
        size_t ElementCount(size_t field) const noexcept;
        /// The string an uncompressed 32-bit field points at: "" for offset 0, null for another field
        /// shape, an element out of range or an offset outside the string blocks.
        const char* String(const Row& row, size_t field, size_t element = 0) const noexcept;
        const std::vector<Row>& Rows() const noexcept { return m_rows; }
        uint32_t LayoutHash() const noexcept { return m_layoutHash; }
        uint32_t TableHash() const noexcept { return m_tableHash; }

    private:
        static constexpr uint32_t kNotString = ~0u;

        void ReadStringShapes(const Metadata& meta, size_t fieldCount);
        void AppendCopies(const std::unordered_map<uint32_t, uint32_t>& copies);
        void BuildIndex();

        uint32_t m_layoutHash = 0;
        uint32_t m_tableHash = 0;
        uint32_t m_recordSize = 0;
        uint64_t m_recordBytes = 0;            // every section's records together
        std::vector<char> m_strings;           // every section's string block, in section order
        std::vector<uint32_t> m_stringOffsets; // per field: its byte offset when it can hold strings, else kNotString
        std::vector<Row> m_rows;
        std::unordered_map<uint32_t, size_t> m_byId;
        std::vector<size_t> m_fieldOffsets; // field i's values are [m_fieldOffsets[i], m_fieldOffsets[i + 1])
    };
}
