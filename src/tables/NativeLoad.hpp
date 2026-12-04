// SPDX-License-Identifier: GPL-3.0-or-later
// What the parts of the native load share: the client's allocator, the client's own rows and the load's state.

#pragma once

#include "tables/Binding.hpp"
#include "tables/NativeTable.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace wxl_db2::tables::native
{
    /// The client's allocator (SMemAlloc, SMemFree): the records and strings the client frees are made by it.
    void* Alloc(size_t bytes, const char* file, int32_t line);
    void Free(void* p);

    /// The client's own rows already in the table: kept, the retail rows of their ids left out.
    struct Stock
    {
        uint32_t rows = 0;
        uint32_t stringBytes = 0;
        int32_t minID = 0, maxID = -1;
        uint8_t* records = nullptr;
        void** byId = nullptr;
        const char* strings = nullptr;

        bool Holds(int32_t id) const { return rows && id >= minID && id <= maxID && byId[id - minID]; }
        size_t Kept(uint32_t recordSize) const
        {
            return rows ? size_t(recordSize) * rows + sizeof(void*) * size_t(maxID - minID + 1) + stringBytes : 0;
        }
    };

    /// One load's inputs and what it owns while it runs: `bytes` is the file, `records` the decoded rows (the load
    /// frees both on a refusal).
    struct LoadState
    {
        const TableBinding& binding;
        const ClientTable& table;
        const char* file;
        int32_t line;
        Report& report;
        const Stock& stock;
        uint8_t* bytes;
        size_t size;
        uint8_t* records = nullptr;
    };

    /// The retail rows as built from the file, before they meet the client's own.
    struct Built
    {
        uint32_t rows = 0;                 // retail rows, copies included
        std::vector<uint8_t> carried;      // per row: which untranslated columns hold an id
    };

    /// Decodes the file into `state.records` (`built.rows` records of the client's layout, zero when the file holds
    /// none). `texts` holds the FileDataID columns' paths the records point at: it outlives the packing of the strings.
    bool BuildRows(LoadState& state, std::deque<std::string>& texts, Built& built);

    /// Joins the built rows to the client's own (`state.stock`): which of its rows stay, the span of the index by id,
    /// the strings packed with the client's. On success `state.records` holds the kept rows then the added.
    bool JoinStock(LoadState& state, Built& built);
}
