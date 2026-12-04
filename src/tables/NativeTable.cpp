// SPDX-License-Identifier: GPL-3.0-or-later
// The retail DB2 read once, its bound columns decoded into the client's records, its index and its strings.

#include "tables/NativeTable.hpp"
#include "tables/TableTexts.hpp"
#include "tables/Sections.hpp"

#include "decode/ByteCursor.hpp"
#include "decode/Stopwatch.hpp"
#include "decode/Wdc5Columns.hpp"
#include "decode/Wdc5Format.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        namespace io = wxl::game::io;
        using wxl::game::Native;

        using namespace sections;

        LogFn g_log = nullptr;

        constexpr int32_t kIndexLine = 0x1C7;   // where the client's load allocates its index by id
        constexpr const char* kIndexFile = ".\\WowClientDB.h";

        void* Alloc(size_t bytes, const char* file, int32_t line)
        {
            return Native<off::SMemAllocFn>(off::SMemAlloc)(bytes, file, line, 0);
        }

        void Free(void* p)
        {
            if (p)
                Native<off::SMemFreeFn>(off::SMemFree)(p, nullptr, 0, 0);
        }

        /// The whole file in one buffer of the client's allocator; null when the archives do not hold it.
        uint8_t* ReadFile(const char* name, size_t& size, bool& absent)
        {
            void* handle = nullptr;
            absent = !io::FileOpen(name, 0, &handle) || !handle;
            if (absent)
                return nullptr;
            uint32_t high = 0;
            size = io::FileSize(handle, &high);
            uint8_t* bytes = size && !high ? static_cast<uint8_t*>(Alloc(size, name, 0)) : nullptr;
            uint32_t got = 0;
            if (bytes && (!io::FileRead(handle, bytes, static_cast<uint32_t>(size), &got) || got != size))
            {
                Free(bytes);
                bytes = nullptr;
            }
            io::FileClose(handle);
            return bytes;
        }
    }

    void SetLog(LogFn log)
    {
        g_log = log;
    }

    bool FileExists(const char* name)
    {
        void* handle = nullptr;
        if (!io::FileOpen(name, 0, &handle) || !handle)
            return false;
        io::FileClose(handle);
        return true;
    }

    namespace
    {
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

        Outcome Load(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                     Report& report, const Stock& stock);
    }

    Outcome LoadNative(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                       Report& report)
    {
        return Load(binding, table, file, line, report, Stock{});
    }

    Outcome AddNative(const TableBinding& binding, const ClientTable& table, uint32_t stringBytes, const char* file,
                      int32_t line, Report& report)
    {
        Stock stock;
        if (*table.loaded && *table.numRecords > 0)
        {
            stock.rows = static_cast<uint32_t>(*table.numRecords);
            stock.stringBytes = stringBytes;
            stock.minID = *table.minID, stock.maxID = *table.maxID;
            stock.records = static_cast<uint8_t*>(*table.records);
            stock.byId = *table.recordsById;
            stock.strings = *table.strings;
        }
        return Load(binding, table, file, line, report, stock);
    }

    namespace
    {
        Outcome Load(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                     Report& report, const Stock& stock)
        {
            report = Report{};
            size_t size = 0;
            bool absent = false;
            Stopwatch watch;
            uint8_t* bytes = ReadFile(binding.file, size, absent);
            report.readMs = watch.Lap();
            if (absent)
                return report.outcome = Outcome::NoFile;
            report.outcome = Outcome::Refused;
            report.fileBytes = size;
            uint8_t* records = nullptr;
            const char* const stringsBefore = *table.strings;
            const auto decode = [&] {
                // FileDataID columns' paths, until the strings are packed. In here: a deque allocates when made.
                std::deque<std::string> texts;
                if (!bytes)
                    return Fail(report, "the file cannot be read whole");
                ByteCursor cursor(bytes, size);
                wdc5::Header header{};
                if (!cursor.Read(header) || header.magic != wdc5::kMagic)
                    return Fail(report, "not a WDC5 file");
                report.layout = header.layoutHash;
                if (header.layoutHash != binding.layout)
                    return Fail(report, "a layout the binding was not written for");
                if (header.fieldCount != binding.shapes.size() || (header.flags & wdc5::kFlagSparse))
                    return Fail(report, "its fields are not the binding's (or the table is sparse)");
                wdc5::Metadata meta;
                if (!wdc5::ReadMetadata(cursor, header, meta, nullptr))
                    return Fail(report, "its field metadata does not decode");
                std::vector<Section> sections;
                std::vector<Copy> copies;
                if (!ReadSections(cursor, header, meta, sections, copies, report))
                    return false;
                // A section without an id list reads each row's id in the id column: one of the file's fields.
                for (const Section& s : sections)
                    if (!s.skipped && s.count && !s.ids && header.idIndex >= header.fieldCount)
                        return Fail(report, "its id column is not one of its fields");

                Decoder decoder{header, meta, sections, binding, std::vector<uint8_t>(header.fieldCount, 0)};
                for (const Section& s : sections)
                    decoder.recordBlob += uint64_t(s.count) * header.recordSize;
                for (const Bound& b : binding.bound)
                    if (b.kind != Kind::Id)
                        decoder.needed[b.field] = 1;
                for (const Untranslated& u : binding.untranslated)
                    decoder.needed[u.field] = 1;
                for (const wdc5::SectionHeader& s : meta.sections)
                    report.sourceStringBytes += s.stringTableSize;

                uint64_t decoded = 0;
                for (const Section& s : sections)
                    decoded += s.skipped ? 0 : s.count;
                std::unordered_map<uint32_t, uint32_t> firstById;   // a copy takes the first row of its source id
                // In 64 bits, then against what one block may hold: the sections' rows are backed by the file's bytes
                // (ReadSections), the client's records are wider than the file's.
                const uint64_t stated = decoded + copies.size();
                if (stated * binding.recordSize > (std::numeric_limits<size_t>::max)() / 2)
                    return Fail(report, "more rows than one block of records can hold");
                const uint32_t rows = static_cast<uint32_t>(stated);
                if (!rows)
                    return true;
                std::vector<uint8_t> carried(rows, 0);   // per row: which untranslated columns hold an id
                records = static_cast<uint8_t*>(Alloc(size_t(binding.recordSize) * rows, file, line));
                if (!records)
                    return Fail(report, "no memory for the records");
                // The record's constructor writes nothing: what no column fills is zero.
                std::memset(records, 0, size_t(binding.recordSize) * rows);
                uint32_t values[kMaxElements];
                uint32_t row = 0;
                for (const Section& s : sections)
                {
                    for (uint32_t r = 0; !s.skipped && r < s.count; ++r, ++row)
                    {
                        uint8_t* rec = records + size_t(row) * binding.recordSize;
                        uint32_t id = s.ids ? s.ids[r] : 0;
                        if (!s.ids && !decoder.Field(s, r, 0, header.idIndex, values))
                            return Fail(report, "a row's id does not decode");
                        id = s.ids ? id : values[0];
                        firstById.emplace(id, row);
                        for (size_t field = 0; field < header.fieldCount; ++field)
                        {
                            if (!decoder.needed[field])
                                continue;
                            if (!decoder.Field(s, r, id, field, values))
                                return Fail(report, "a bound column does not decode");
                            for (const Bound& b : binding.bound)
                            {
                                if (b.kind == Kind::Id || b.field != field)
                                    continue;
                                const uint32_t raw = values[b.element];
                                if (b.kind == Kind::FileName)
                                {
                                    const FileColumn& column = FileOf(binding, b.offset, static_cast<int16_t>(b.field));
                                    // A column overriding an earlier one of the field: only where it names a file.
                                    if (column.overrides && !raw)
                                        continue;
                                    bool named = false;
                                    const char* text = FileNameOf(column, raw, texts, named);
                                    report.unnamed += raw && !named;
                                    if (column.overrides && !named)
                                        continue;
                                    std::memcpy(rec + b.offset, &text, sizeof text);
                                }
                                else if (b.kind == Kind::String)
                                {
                                    const char* text = decoder.String(s, r, field, b.element, raw);
                                    if (!text)
                                        return Fail(report, "a string points outside the string blocks");
                                    std::memcpy(rec + b.offset, &text, sizeof text);
                                }
                                else
                                {
                                    const uint32_t v = Widen(raw, b.cast);
                                    std::memcpy(rec + b.offset, &v, 4);
                                }
                            }
                            for (size_t u = 0; u < binding.untranslated.size() && u < 8; ++u)
                                if (binding.untranslated[u].field == field && values[0])
                                    carried[row] |= uint8_t(1u << u);
                        }
                        for (const Bound& b : binding.bound)
                            if (b.kind == Kind::Id)
                                std::memcpy(rec + b.offset, &id, 4);
                    }
                }
                // Copies in the file's order, each from the first row of its source id (earlier copies included).
                for (const Copy& c : copies)
                {
                    const auto from = firstById.find(c.source);
                    if (from == firstById.end())
                        return Fail(report, "a copy names an id the table lacks");
                    uint8_t* rec = records + size_t(row) * binding.recordSize;
                    std::memcpy(rec, records + size_t(from->second) * binding.recordSize, binding.recordSize);
                    for (const Bound& b : binding.bound)
                        if (b.kind == Kind::Id)
                            std::memcpy(rec + b.offset, &c.destination, 4);
                    carried[row] = carried[from->second];
                    firstById.emplace(c.destination, row++);
                }
                report.copies = static_cast<uint32_t>(copies.size());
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
            };
            // Memory running out in the decoding refuses the file as a damaged one: no exception leaves the load, which
            // the client calls. Nothing of the client's table has changed where the decoding can throw.
            bool ok = false;
            try
            {
                ok = decode();
            }
            catch (const std::exception&)
            {
                Fail(report, "not enough memory to decode it");
            }
            report.decodeMs = watch.Lap();

            if (!ok)
            {
                Free(records);
                Free(bytes);
                if (g_log)
                {
                    char text[256];
                    std::snprintf(text, sizeof text, "%s: %s left to the client's own table: %s", binding.table, binding.file,
                                  report.why);
                    g_log(true, text);
                }
                return report.outcome = Outcome::Refused;
            }
            // Nothing to add: the client's own table stays as it loaded it.
            if (stock.rows && !report.addedRows)
            {
                Free(records);
                Free(bytes);
                report.rows = report.stockRows = stock.rows;
                report.recordBytes = size_t(binding.recordSize) * stock.rows;
                report.byIdBytes = sizeof(void*) * size_t(stock.maxID - stock.minID + 1);
                report.stringBytes = stock.stringBytes;
                report.peakBytes = stock.Kept(binding.recordSize) + report.fileBytes + size_t(binding.recordSize) *
                                   (report.shadowedRows);
                if (g_log)
                {
                    char text[256];
                    std::snprintf(text, sizeof text, "%s: %u rows of the client's file kept, none added from %s (%u of its "
                                  "rows hold ids the file has); read in %.2f ms, decoded in %.2f ms", binding.table, stock.rows,
                                  binding.file, report.shadowedRows, report.readMs, report.decodeMs);
                    g_log(false, text);
                }
                return report.outcome = Outcome::Loaded;
            }
            // An empty table stays unloaded, as the client leaves one.
            const uint32_t rows = report.rows;
            *table.numRecords = static_cast<int32_t>(rows);
            if (rows)
            {
                // The index by id, built as the client builds it.
                *table.maxID = 0;
                *table.minID = 0xFFFFFFF;
                const auto idOf = [&](uint32_t r) {
                    int32_t id;
                    std::memcpy(&id, records + size_t(r) * binding.recordSize + binding.idOffset, 4);
                    return id;
                };
                for (uint32_t r = 0; r < rows; ++r)
                {
                    *table.maxID = idOf(r) > *table.maxID ? idOf(r) : *table.maxID;
                    *table.minID = idOf(r) < *table.minID ? idOf(r) : *table.minID;
                }
                // The span was checked before anything of the client's table changed. The client's allocator ends the
                // game rather than return null; a stand-in that does leaves the table empty.
                const size_t slots = IndexSlots(*table.minID, *table.maxID);
                void** byId = slots ? static_cast<void**>(Alloc(slots * sizeof(void*), kIndexFile, kIndexLine)) : nullptr;
                if (!byId)
                {
                    Free(records);
                    Free(bytes);
                    if (*table.strings != stringsBefore)
                        Free(const_cast<char*>(*table.strings));
                    *table.strings = nullptr;
                    *table.records = nullptr;
                    *table.recordsById = nullptr;
                    *table.numRecords = 0;
                    *table.maxID = 0;
                    *table.minID = 0xFFFFFFF;
                    *table.loaded = 0;
                    Fail(report, "no memory for the index by id: the table is left empty");
                    if (g_log)
                    {
                        char text[256];
                        std::snprintf(text, sizeof text, "%s: %s: %s", binding.table, binding.file, report.why);
                        g_log(true, text);
                    }
                    return report.outcome = Outcome::Refused;
                }
                std::memset(byId, 0, slots * sizeof(void*));
                for (uint32_t r = 0; r < rows; ++r)
                    byId[idOf(r) - *table.minID] = records + size_t(r) * binding.recordSize;
                *table.records = records;
                *table.recordsById = byId;
                *table.loaded = 1;
                report.recordBytes = size_t(binding.recordSize) * rows;
                report.byIdBytes = slots * sizeof(void*);
            }
            // The file and the table at once; joining, the client's first table and the decoded rows beside them.
            report.peakBytes = std::max(report.peakBytes, report.fileBytes + report.recordBytes + report.byIdBytes +
                                                              report.stringBytes);
            Free(bytes);
            if (g_log)
            {
                char text[640];
                int n = report.replacedRows
                    ? std::snprintf(text, sizeof text, "%s: %u rows of the client's file kept (%u replaced), %u retail rows "
                                    "from %s (%u copies, %u encrypted sections, %u rows under a key left out); kept %zu bytes",
                                    binding.table, report.stockRows, report.replacedRows, report.addedRows, binding.file,
                                    report.copies, report.encryptedSections, report.encryptedSkipped,
                                    report.recordBytes + report.byIdBytes + report.stringBytes)
                    : std::snprintf(text, sizeof text, "%s: %u rows of the client's file kept, %u added from %s (%u of "
                                    "its rows hold ids the file has; %u copies, %u encrypted sections, %u rows under a key "
                                    "left out); kept %zu bytes", binding.table, report.stockRows, report.addedRows,
                                    binding.file, report.shadowedRows, report.copies, report.encryptedSections,
                                    report.encryptedSkipped, report.recordBytes + report.byIdBytes + report.stringBytes);
                for (size_t u = 0; u < binding.untranslated.size() && u < 8 && n > 0 && size_t(n) < sizeof text; ++u)
                    n += std::snprintf(text + n, sizeof text - n, "%s %s not carried in %u rows", u ? "," : ";",
                                       binding.untranslated[u].column, report.untranslated[u]);
                if (!binding.files.empty() && n > 0 && size_t(n) < sizeof text)
                    n += std::snprintf(text + n, sizeof text - n, "; %u file ids no listfile names yet", report.unnamed);
                if (n > 0 && size_t(n) < sizeof text)
                    n += std::snprintf(text + n, sizeof text - n, "; read in %.2f ms, decoded and joined in %.2f ms",
                                       report.readMs, report.decodeMs);
                g_log(false, text);
            }
            return report.outcome = Outcome::Loaded;
        }
    }
}
