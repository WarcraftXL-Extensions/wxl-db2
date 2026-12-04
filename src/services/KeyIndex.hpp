// SPDX-License-Identifier: GPL-3.0-or-later
// A table's rows ordered by one key, for the lookups the decoder has no index for: the rows of one parent and the first
// row holding a value.

#pragma once

#include "table/Db2Table.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

namespace wxl_db2
{
    /// Where a key is read from: a row's parent id (the file's relationship block) or element 0 of a physical field.
    struct KeySource
    {
        bool parentId = false;
        size_t field = 0;
    };

    /// The rows of one table in the order of a key, ties in file order: 4 bytes a row. It reads the keys back from the
    /// table, which must be the one it was built from and stay alive.
    class KeyIndex
    {
    public:
        /// Orders the rows of `table` by `source`'s key.
        void Build(const Table& table, KeySource source)
        {
            const size_t count = table.Rows().size();
            std::vector<uint32_t> keys(count);
            for (size_t i = 0; i < count; ++i) keys[i] = Key(table, source, static_cast<uint32_t>(i));
            std::vector<uint32_t> order(count);
            std::iota(order.begin(), order.end(), 0u);
            std::sort(order.begin(), order.end(), [&keys](uint32_t a, uint32_t b) { return keys[a] != keys[b] ? keys[a] < keys[b] : a < b; });
            m_order = std::move(order);
        }

        /// The positions [first, last) of the rows whose key is `key`, in file order; Row() turns one into the row's index.
        std::pair<size_t, size_t> Range(const Table& table, KeySource source, uint32_t key) const
        {
            const auto less = [&](uint32_t row) { return Key(table, source, row) < key; };
            const auto notAbove = [&](uint32_t row) { return Key(table, source, row) <= key; };
            const auto first = std::partition_point(m_order.begin(), m_order.end(), less);
            const auto last = std::partition_point(first, m_order.end(), notAbove);
            return { static_cast<size_t>(first - m_order.begin()), static_cast<size_t>(last - m_order.begin()) };
        }

        /// The index in Table::Rows() of the row at `position` of the order.
        uint32_t Row(size_t position) const noexcept { return m_order[position]; }

    private:
        static uint32_t Key(const Table& table, KeySource source, uint32_t row) noexcept
        {
            const wdc5::Row& handle = table.Rows()[row];
            return source.parentId ? handle.parentId : table.Value(handle, source.field, 0);
        }

        std::vector<uint32_t> m_order;
    };
}
