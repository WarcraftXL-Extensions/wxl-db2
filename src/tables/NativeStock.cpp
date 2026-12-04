// SPDX-License-Identifier: GPL-3.0-or-later
// The decoded rows beside the client's own: which of its rows stay, the index by id's span, one block of strings.

#include "tables/NativeLoad.hpp"
#include "tables/TableTexts.hpp"
#include "tables/Sections.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unordered_set>
#include <vector>

namespace wxl_db2::tables::native
{
    using namespace sections;

    bool JoinStock(LoadState& state, Built& built)
    {
        const TableBinding& binding = state.binding;
        const ClientTable& table = state.table;
        const char* const file = state.file;
        const int32_t line = state.line;
        Report& report = state.report;
        const Stock& stock = state.stock;
        uint8_t*& records = state.records;
        const uint32_t rows = built.rows;
        std::vector<uint8_t>& carried = built.carried;

        // With retailWins: retail rows replace the client's rows of the same ids (preserving untranslated
        // stock fields such as sound and blood ids). Otherwise the client's own rows win.
        std::vector<uint32_t> keptStock;
        uint32_t added = 0;
        if (binding.retailWins && stock.rows)
        {
            std::unordered_set<int32_t> retailIds;
            retailIds.reserve(rows);
            for (uint32_t r = 0; r < rows; ++r)
            {
                uint8_t* rec = records + size_t(r) * binding.recordSize;
                int32_t id;
                std::memcpy(&id, rec + binding.idOffset, 4);
                retailIds.insert(id);
                if (stock.Holds(id))
                {
                    const auto* oldRec = static_cast<const uint8_t*>(stock.byId[id - stock.minID]);
                    for (const Untranslated& u : binding.untranslated)
                        std::memcpy(rec + u.offset, oldRec + u.offset, 4);
                }
            }
            added = rows;
            keptStock.reserve(stock.rows);
            for (uint32_t r = 0; r < stock.rows; ++r)
            {
                int32_t id;
                std::memcpy(&id, stock.records + size_t(r) * binding.recordSize + binding.idOffset, 4);
                if (retailIds.count(id))
                    ++report.replacedRows;
                else
                    keptStock.push_back(r);
            }
            report.shadowedRows = 0;
            report.stockRows = static_cast<uint32_t>(keptStock.size());
        }
        else
        {
            for (uint32_t r = 0; r < rows; ++r)
            {
                int32_t id;
                std::memcpy(&id, records + size_t(r) * binding.recordSize + binding.idOffset, 4);
                if (stock.Holds(id))
                    continue;
                if (added != r)
                    std::memcpy(records + size_t(added) * binding.recordSize, records + size_t(r) * binding.recordSize,
                                binding.recordSize);
                carried[added++] = carried[r];
            }
            report.shadowedRows = rows - added;
            report.stockRows = stock.rows;
        }
        for (uint32_t r = 0; r < added; ++r)
            for (size_t u = 0; u < 8; ++u)
                report.untranslated[u] += (carried[r] >> u) & 1u;
        report.addedRows = added;
        report.rows = report.stockRows + added;
        // The index by id the table then holds, over the client's kept ids and the added ones (the bounds as
        // the client starts them): refused before anything of the client's table changes when it spans too far.
        if (added)
        {
            int32_t lowest = 0xFFFFFFF;
            int32_t highest = 0;
            if (binding.retailWins && stock.rows)
            {
                for (uint32_t r : keptStock)
                {
                    int32_t id;
                    std::memcpy(&id, stock.records + size_t(r) * binding.recordSize + binding.idOffset, 4);
                    lowest = std::min(lowest, id), highest = std::max(highest, id);
                }
            }
            else if (stock.rows)
            {
                lowest = std::min(stock.minID, 0xFFFFFFF);
                highest = std::max(stock.maxID, 0);
            }
            for (uint32_t r = 0; r < added; ++r)
            {
                int32_t id;
                std::memcpy(&id, records + size_t(r) * binding.recordSize + binding.idOffset, 4);
                lowest = std::min(lowest, id), highest = std::max(highest, id);
            }
            if (!IndexSlots(lowest, highest))
            {
                std::snprintf(report.why, sizeof report.why, "its ids %d to %d span more than an index by id may "
                              "hold (%u)", lowest, highest, kMaxIndexSlots);
                return false;
            }
        }
        if (!stock.rows)
            return PackStrings(records, added, binding, file, line, table, report) ||
                   Fail(report, "no memory for the strings");
        if (!added)
            return true;
        // One block: the client's own bytes, then the added rows' texts; one table: its kept rows, then the added.
        const char* before = stock.strings;
        if (!PackStrings(records, added, binding, file, line, table, report, stock.strings, stock.stringBytes))
            return Fail(report, "no memory for the strings");
        uint8_t* joined = static_cast<uint8_t*>(Alloc(size_t(binding.recordSize) * report.rows, file, line));
        if (!joined)
        {
            Free(const_cast<char*>(*table.strings));
            *table.strings = before;
            return Fail(report, "no memory for the records");
        }
        report.peakBytes = stock.Kept(binding.recordSize) + report.fileBytes + size_t(binding.recordSize) * rows +
                           report.stringBytes + size_t(binding.recordSize) * report.rows;
        // Each text field once, though several columns may fill it (a FileColumn that overrides another).
        const auto first = [&](const Bound& b) {
            for (const Bound& o : binding.bound)
                if (IsText(o.kind) && o.offset == b.offset)
                    return &o == &b;
            return false;
        };
        if (binding.retailWins)
        {
            for (uint32_t i = 0; i < keptStock.size(); ++i)
            {
                uint8_t* dst = joined + size_t(i) * binding.recordSize;
                std::memcpy(dst, stock.records + size_t(keptStock[i]) * binding.recordSize, binding.recordSize);
                for (const Bound& b : binding.bound)
                    if (IsText(b.kind) && first(b))
                    {
                        auto& slot = *reinterpret_cast<const char**>(dst + b.offset);
                        slot = *table.strings + (slot - before);
                    }
            }
        }
        else
        {
            std::memcpy(joined, stock.records, size_t(binding.recordSize) * stock.rows);
            for (uint32_t r = 0; r < stock.rows; ++r)
                for (const Bound& b : binding.bound)
                    if (IsText(b.kind) && first(b))
                    {
                        auto& slot = *reinterpret_cast<const char**>(joined + size_t(r) * binding.recordSize + b.offset);
                        slot = *table.strings + (slot - before);
                    }
        }
        std::memcpy(joined + size_t(report.stockRows) * binding.recordSize, records, size_t(binding.recordSize) * added);
        Free(records);
        records = joined;
        Free(stock.records);
        Free(stock.byId);
        Free(const_cast<char*>(before));
        return true;
    }
}
