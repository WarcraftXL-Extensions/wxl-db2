// SPDX-License-Identifier: GPL-3.0-or-later
// A WDC5 table decoded into flat storage: one packed block of values with a fixed record stride, one string
// blob, and an id index (a dense array or sorted ids). Rows are small handles into it. Sparse tables (records reached
// through an offset map, strings inline) decode into the same storage.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace wxl_db2
{
    class ByteCursor;
}

namespace wxl_db2::wdc5
{
    struct Metadata;

    /// What the caller knows of one physical field: how many elements it holds, and whether they are strings.
    /// A sparse table stores its strings inline, NUL-terminated, in place of a field's bytes: only the declaration says
    /// which fields they are (the file gives a string field the width of a 32-bit integer). Other tables find their
    /// strings by the field's shape and ignore `string`.
    struct FieldShape
    {
        uint16_t elements = 1;
        bool string = false;
    };

    /// A row's handle: 12 bytes, and its address is stable for the table's lifetime. A copy-table row shares
    /// its source's values (same `record`); only its id (and the relationship it was given) differs.
    struct Row
    {
        uint32_t id = 0;
        uint32_t parentId = 0; // from the relationship block, 0 when the row has none
        uint32_t record = 0;   // its record's index across every section: values and string offsets count from it
    };

    /// Where the table's bytes sit.
    struct Footprint
    {
        size_t rows = 0;        // rows, copies included
        size_t records = 0;     // distinct stored records
        size_t rowBytes = 0;    // the Row handles
        size_t valueBytes = 0;  // the packed values
        size_t stringBytes = 0; // the string blob
        size_t indexBytes = 0;  // the id index
        size_t metaBytes = 0;   // per-field and per-column layout
        bool denseIndex = false;
        uint32_t stride = 0;    // bytes per record
        size_t Total() const noexcept { return rowBytes + valueBytes + stringBytes + indexBytes + metaBytes; }
    };

    /// The id index is a dense array when the ids span at most kDenseRatio times the row count (at most 8 bytes
    /// a row, what the sorted form costs at worst, for a lookup without a search); otherwise sorted ids.
    constexpr uint64_t kDenseRatio = 2;

    /// Whether each field is read from its own bit offset (the default), or each after the one before as the decoder
    /// read them before 2026-11-07: for a tool comparing the two (Wdc5OffsetsCompare), never set by the extension.
    void ReadFieldsAtTheirOffsets(bool on);

    class Table
    {
    public:
        /// Decodes `bytes`; `shapes` must list every physical field. A non-zero `expectedLayoutHash`
        /// must match the file's. On failure `error` says why.
        bool Load(const void* bytes, size_t size, const std::vector<FieldShape>& shapes,
                  uint32_t expectedLayoutHash, std::string* error = nullptr);

        /// The shapes (elements per field) a file implies, for tools that have no definition for it.
        static bool DiscoverShapes(const void* bytes, size_t size, std::vector<FieldShape>& shapes,
                                   std::string* error = nullptr);

        const Row* Find(uint32_t id) const noexcept;
        uint32_t Value(const Row& row, size_t field, size_t element = 0) const noexcept;
        size_t ElementCount(size_t field) const noexcept;
        /// The string an uncompressed 32-bit field points at: "" for offset 0, null for another field
        /// shape, an element out of range or an offset outside the string blocks. In a sparse table: a field declared
        /// a string (FieldShape::string), null for any other; its Value is then the string's place in the blob.
        const char* String(const Row& row, size_t field, size_t element = 0) const noexcept;
        const std::vector<Row>& Rows() const noexcept { return m_rows; }
        uint32_t LayoutHash() const noexcept { return m_layoutHash; }
        uint32_t TableHash() const noexcept { return m_tableHash; }
        /// Whether the file was sparse (records reached through an offset map, strings inline).
        bool Sparse() const noexcept { return m_sparse; }
        /// Sections left out for their encryption key (none is known): their rows are absent.
        uint32_t SkippedSections() const noexcept { return m_skippedSections; }
        Footprint Measure() const noexcept;

    private:
        static constexpr uint32_t kNotString = ~0u;
        static constexpr uint32_t kNoRow = ~0u;

        bool Decode(const void* bytes, size_t size, const std::vector<FieldShape>& shapes, uint32_t expectedLayoutHash,
                    std::string* error);

        void ReadStringShapes(const Metadata& meta, size_t fieldCount);
        bool DecodeSparse(ByteCursor& cursor, const struct Header& header, const Metadata& meta,
                          const std::vector<FieldShape>& shapes, std::vector<std::pair<uint32_t, uint32_t>>& copies,
                          std::string* error);
        void AppendCopies(std::vector<std::pair<uint32_t, uint32_t>>& copies);
        void Pack(const std::vector<uint32_t>& wide);
        void BuildIndex();
        uint32_t ReadColumn(uint32_t record, size_t column) const noexcept;

        uint32_t m_layoutHash = 0;
        uint32_t m_tableHash = 0;
        bool m_sparse = false;
        uint32_t m_skippedSections = 0;
        uint32_t m_recordSize = 0;
        uint64_t m_recordBytes = 0;            // every section's records together
        std::vector<char> m_strings;           // every section's string block, in section order (sparse: each distinct
                                               // inline string once, "" at 0)
        std::vector<uint32_t> m_stringOffsets; // per field: its byte offset when it can hold strings, else kNotString
                                               // (sparse: 0 for a declared string field)
        std::vector<Row> m_rows;
        std::vector<size_t> m_fieldOffsets; // field i's columns are [m_fieldOffsets[i], m_fieldOffsets[i + 1])

        // Values: one block, m_stride bytes a record, each column as wide as its largest value needs (0, 1, 2 or 4).
        std::vector<uint8_t> m_data;
        std::vector<uint32_t> m_columnOffset; // a column's byte position in a record
        std::vector<uint8_t> m_columnWidth;
        uint32_t m_stride = 0;
        uint32_t m_recordCount = 0; // stored records (rows minus copies)

        // Index: dense (m_denseRows[id - m_minId], kNoRow when absent) or sorted ids; m_sortedRows maps a sorted
        // position to a row and stays empty when the rows already ascend by id.
        bool m_dense = false;
        uint32_t m_minId = 0;
        std::vector<uint32_t> m_denseRows;
        std::vector<uint32_t> m_sortedIds;
        std::vector<uint32_t> m_sortedRows;
    };
}
