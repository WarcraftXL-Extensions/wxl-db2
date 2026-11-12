// SPDX-License-Identifier: GPL-3.0-or-later
// Rows built from retail tables joined to the client's own table: one table, one index, one string block.

#include "tables/NativeTable.hpp"
#include "tables/TableTexts.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <unordered_set>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        using wxl::game::Native;

        constexpr int32_t kIndexLine = 0x1C7;   // where the client's load allocates its index by id (NativeTable.cpp)
        constexpr const char* kIndexFile = ".\\WowClientDB.h";

        LogFn g_joinLog = nullptr;

        void* Alloc(size_t bytes, const char* file, int32_t line)
        {
            return Native<off::SMemAllocFn>(off::SMemAlloc)(bytes, file, line, 0);
        }

        void Free(void* p)
        {
            if (p)
                Native<off::SMemFreeFn>(off::SMemFree)(p, nullptr, 0, 0);
        }

        int32_t IdAt(const uint8_t* records, uint32_t r, const TableBinding& b)
        {
            int32_t id;
            std::memcpy(&id, records + size_t(r) * b.recordSize + b.idOffset, 4);
            return id;
        }

        /// Each text field of the binding once (several bound columns may fill one field).
        std::vector<uint16_t> TextFields(const TableBinding& b)
        {
            std::vector<uint16_t> out;
            for (const Bound& x : b.bound)
                if (IsText(x.kind) && std::find(out.begin(), out.end(), x.offset) == out.end())
                    out.push_back(x.offset);
            return out;
        }
    }

    // The join itself; JoinRows contains what it throws.
    static Outcome Join(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, uint8_t* records,
                        uint32_t rows, const char* file, int32_t line, Report& report, DropStockFn drop, void* context);

    Outcome JoinRows(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, uint8_t* records,
                     uint32_t rows, const char* file, int32_t line, Report& report, DropStockFn drop, void* context)
    {
        // Memory running out in the join refuses it: no exception leaves a load the client calls. Where the join can
        // throw, `records` is still its to free and nothing of the client's table has changed.
        try
        {
            return Join(binding, table, stringBytes, records, rows, file, line, report, drop, context);
        }
        catch (const std::exception&)
        {
            Free(records);
            report.outcome = Outcome::Refused;
            std::snprintf(report.why, sizeof report.why, "not enough memory to join the rows: the client's own table stays");
            if (g_joinLog)
            {
                char text[256];
                std::snprintf(text, sizeof text, "%s: %s", binding.table, report.why);
                g_joinLog(true, text);
            }
            return report.outcome;
        }
    }

    static Outcome Join(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, uint8_t* records,
                        uint32_t rows, const char* file, int32_t line, Report& report, DropStockFn drop, void* context)
    {
        report = Report{};
        report.outcome = Outcome::Loaded;
        const uint32_t size = binding.recordSize;
        const bool stock = *table.loaded && *table.numRecords > 0;
        const uint32_t stockRows = stock ? static_cast<uint32_t>(*table.numRecords) : 0;
        const auto* stockRecords = stock ? static_cast<const uint8_t*>(*table.records) : nullptr;
        const int32_t minID = stock ? *table.minID : 0, maxID = stock ? *table.maxID : -1;
        void** stockById = stock ? *table.recordsById : nullptr;
        const auto holds = [&](int32_t id) { return stock && id >= minID && id <= maxID && stockById[id - minID]; };

        // The built rows the join keeps (the client's of the same id win without retailWins), packed to the front.
        std::unordered_set<int32_t> built;
        uint32_t added = 0;
        for (uint32_t r = 0; r < rows; ++r)
        {
            const int32_t id = IdAt(records, r, binding);
            if (!binding.retailWins && holds(id))
                continue;
            built.insert(id);
            if (added != r)
                std::memmove(records + size_t(added) * size, records + size_t(r) * size, size);
            ++added;
        }
        report.shadowedRows = rows - added;
        // The client's rows it keeps: those of no built id (retailWins) the caller does not leave out.
        std::vector<uint32_t> kept;
        kept.reserve(stockRows);
        for (uint32_t r = 0; r < stockRows; ++r)
        {
            const uint8_t* rec = stockRecords + size_t(r) * size;
            if (binding.retailWins && built.count(IdAt(stockRecords, r, binding)))
                ++report.replacedRows;
            else if (drop && drop(rec, context))
                ++report.droppedRows;
            else
                kept.push_back(r);
        }
        report.stockRows = static_cast<uint32_t>(kept.size());
        report.addedRows = added;
        report.rows = report.stockRows + added;
        // The index by id over the rows kept and built (the bounds as the client starts them).
        int32_t lowest = 0xFFFFFFF, highest = 0;
        for (uint32_t r = 0; r < added; ++r)
            lowest = std::min(lowest, IdAt(records, r, binding)), highest = std::max(highest, IdAt(records, r, binding));
        for (uint32_t r : kept)
            lowest = std::min(lowest, IdAt(stockRecords, r, binding)), highest = std::max(highest, IdAt(stockRecords, r, binding));

        const auto log = [&](bool warning) {
            if (!g_joinLog)
                return;
            char text[320];
            std::snprintf(text, sizeof text, "%s: %u retail rows, %u rows of the client's file replaced, %u left out with "
                          "them, %u kept%s; kept %zu bytes%s%s", binding.table, report.addedRows, report.replacedRows,
                          report.droppedRows, report.stockRows, report.shadowedRows ? " (retail rows of ids the file "
                          "holds left out)" : "", report.recordBytes + report.byIdBytes + report.stringBytes,
                          report.why[0] ? ": " : "", report.why);
            g_joinLog(warning, text);
        };

        // Nothing changes: the client's table stays as it loaded it.
        if (!added && !report.replacedRows && !report.droppedRows)
        {
            Free(records);
            report.recordBytes = size_t(size) * stockRows;
            report.byIdBytes = stock ? sizeof(void*) * size_t(maxID - minID + 1) : 0;
            report.stringBytes = stockRows ? stringBytes : 0;
            log(false);
            return report.outcome;
        }

        // Ids spanning more than an index may hold (kMaxIndexSlots): refused before anything of the table changes.
        if (report.rows && !IndexSlots(lowest, highest))
        {
            Free(records);
            std::snprintf(report.why, sizeof report.why, "ids %d to %d from %s span more than an index by id may hold (%u): "
                          "the client's own table stays", lowest, highest, binding.file, kMaxIndexSlots);
            log(true);
            return report.outcome = Outcome::Refused;
        }

        // One block: the client's own bytes, then the built rows' texts.
        const char* before = stock ? *table.strings : nullptr;
        const std::vector<uint16_t> texts = TextFields(binding);
        if (!PackStrings(records, added, binding, file, line, table, report, before, stock ? stringBytes : 0))
        {
            Free(records);
            std::snprintf(report.why, sizeof report.why, "no memory for the strings: the client's own table stays");
            log(true);
            return report.outcome = Outcome::Refused;
        }
        const uint32_t total = report.rows;
        uint8_t* joined = total ? static_cast<uint8_t*>(Alloc(size_t(size) * total, file, line)) : nullptr;
        if (total && !joined)
        {
            Free(const_cast<char*>(*table.strings));
            *table.strings = before;
            Free(records);
            std::snprintf(report.why, sizeof report.why, "no memory for the records: the client's own table stays");
            log(true);
            return report.outcome = Outcome::Refused;
        }
        for (uint32_t i = 0; i < kept.size(); ++i)
        {
            uint8_t* rec = joined + size_t(i) * size;
            std::memcpy(rec, stockRecords + size_t(kept[i]) * size, size);
            for (uint16_t at : texts)
            {
                auto& slot = *reinterpret_cast<const char**>(rec + at);
                slot = *table.strings + (slot - before);
            }
        }
        if (added)
            std::memcpy(joined + size_t(kept.size()) * size, records, size_t(size) * added);
        Free(records);

        // The index by id, built as the client builds it (a later row of an id wins).
        int32_t lo = 0xFFFFFFF, hi = 0;
        for (uint32_t r = 0; r < total; ++r)
        {
            lo = std::min(lo, IdAt(joined, r, binding));
            hi = std::max(hi, IdAt(joined, r, binding));
        }
        void** byId = nullptr;
        size_t slots = 0;
        if (total)
        {
            slots = IndexSlots(lo, hi);   // the bounds checked above
            byId = static_cast<void**>(Alloc(slots * sizeof(void*), kIndexFile, kIndexLine));
            if (!byId)
            {
                Free(joined);
                Free(const_cast<char*>(*table.strings));
                *table.strings = before;
                std::snprintf(report.why, sizeof report.why, "no memory for the index: the client's own table stays");
                log(true);
                return report.outcome = Outcome::Refused;
            }
            std::memset(byId, 0, slots * sizeof(void*));
            for (uint32_t r = 0; r < total; ++r)
                byId[IdAt(joined, r, binding) - lo] = joined + size_t(r) * size;
        }
        if (stock)
        {
            Free(*table.records);
            Free(stockById);
            Free(const_cast<char*>(before));
        }
        *table.records = joined;
        *table.recordsById = byId;
        *table.numRecords = static_cast<int32_t>(total);
        *table.minID = total ? lo : 0xFFFFFFF;
        *table.maxID = total ? hi : 0;
        *table.loaded = total ? 1 : *table.loaded;
        report.recordBytes = size_t(size) * total;
        report.byIdBytes = slots * sizeof(void*);
        log(false);
        return report.outcome;
    }

    void SetJoinLog(LogFn log) { g_joinLog = log; }
}
