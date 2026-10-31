// SPDX-License-Identifier: GPL-3.0-or-later
// The retail DB2 read once, its bound columns decoded into the client's records, its index and its strings.

#include "tables/NativeTable.hpp"

#include "decode/ByteCursor.hpp"
#include "decode/Wdc5Columns.hpp"
#include "decode/Wdc5Format.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        namespace io = wxl::game::io;
        using wxl::game::Native;

        LogFn g_log = nullptr;

        constexpr uint32_t kMaxElements = 256;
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

        /// One section as the file lays it out; `skipped` when it is under a key the file was written without.
        struct Section
        {
            const uint8_t* records = nullptr;
            const char* strings = nullptr;
            uint32_t count = 0;
            uint32_t stringBytes = 0;
            uint32_t firstRecord = 0;   // across every section: string positions count from it
            uint32_t firstString = 0;
            const uint32_t* ids = nullptr;
            bool skipped = false;
        };

        struct Copy
        {
            uint32_t destination, source;
        };

        bool Fail(Report& report, const char* why)
        {
            std::snprintf(report.why, sizeof report.why, "%s", why);
            return false;
        }

        bool ReadSections(ByteCursor& cursor, const wdc5::Header& header, const wdc5::Metadata& meta,
                          std::vector<Section>& out, std::vector<Copy>& copies, Report& report)
        {
            uint32_t firstRecord = 0, firstString = 0;
            for (const wdc5::SectionHeader& s : meta.sections)
            {
                Section section;
                section.count = s.recordCount;
                section.stringBytes = s.stringTableSize;
                section.firstRecord = firstRecord;
                section.firstString = firstString;
                const size_t recordBytes = size_t(s.recordCount) * header.recordSize;
                if (!cursor.Seek(s.fileOffset) || !cursor.Skip(recordBytes))
                    return Fail(report, "a section's records lie outside the file");
                section.records = cursor.Data() + s.fileOffset;
                section.strings = reinterpret_cast<const char*>(cursor.Data() + cursor.Position());
                if (!cursor.Skip(s.stringTableSize))
                    return Fail(report, "a section's strings lie outside the file");
                if (s.idListSize % 4 || (s.idListSize && s.idListSize / 4 != s.recordCount))
                    return Fail(report, "a section's id list does not match its records");
                section.ids = reinterpret_cast<const uint32_t*>(cursor.Data() + cursor.Position());
                if (!cursor.Skip(s.idListSize))
                    return Fail(report, "a section's id list lies outside the file");
                if (!s.idListSize)
                    section.ids = nullptr;
                for (uint32_t i = 0; i < s.copyTableCount; ++i)
                {
                    Copy copy{};
                    if (!cursor.Read(copy.destination) || !cursor.Read(copy.source))
                        return Fail(report, "a section's copy table lies outside the file");
                    if (copy.destination != copy.source)
                        copies.push_back(copy);
                }
                if (s.offsetMapIdCount)
                    return Fail(report, "a sparse section (offset map)");
                if (s.relationshipDataSize && !cursor.Skip(s.relationshipDataSize))
                    return Fail(report, "a section's relationships lie outside the file");
                // A section under a key the file was written without holds zero records: left out, counted.
                if (s.tactKeyLookup)
                {
                    ++report.encryptedSections;
                    section.skipped = std::all_of(section.records, section.records + recordBytes, [](uint8_t b) { return !b; });
                    report.encryptedSkipped += section.skipped ? s.recordCount : 0;
                }
                firstRecord += s.recordCount;
                firstString += s.stringTableSize;
                out.push_back(section);
            }
            report.sections = static_cast<uint32_t>(out.size());
            return true;
        }

        /// The decoder's own reading of one record's needed fields.
        struct Decoder
        {
            const wdc5::Header& header;
            const wdc5::Metadata& meta;
            const std::vector<Section>& sections;
            const TableBinding& binding;
            std::vector<uint8_t> needed;   // per physical field
            uint64_t recordBlob = 0;       // every section's records, which string positions count past

            bool Field(const Section& s, uint32_t r, uint32_t id, size_t field, uint32_t* values) const
            {
                BitReader bits(s.records + size_t(r) * header.recordSize, header.recordSize);
                if (!bits.SeekBit(meta.columns[field].recordOffsetBits))
                    return false;
                const uint16_t elements = wdc5::ColumnElements(meta.columns[field], binding.shapes[field]);
                return elements == binding.shapes[field] && elements <= kMaxElements &&
                       wdc5::DecodeField(bits, id, meta, field, elements, values, nullptr);
            }

            /// A string field's text in the file's string blocks: "" for none, null when it points outside.
            const char* String(const Section& s, uint32_t r, size_t field, uint16_t element, uint32_t distance) const
            {
                if (!distance)
                    return "";
                const uint64_t at = uint64_t(s.firstRecord + r) * header.recordSize + meta.fields[field].offset +
                                    element * 4u + distance;
                if (at < recordBlob)
                    return nullptr;
                const uint64_t inStrings = at - recordBlob;
                for (const Section& owner : sections)
                    if (inStrings >= owner.firstString && inStrings < uint64_t(owner.firstString) + owner.stringBytes)
                    {
                        const char* text = owner.strings + (inStrings - owner.firstString);
                        const size_t room = size_t(owner.strings + owner.stringBytes - text);
                        return std::memchr(text, 0, room) ? text : nullptr;
                    }
                return nullptr;
            }
        };

        uint32_t Widen(uint32_t raw, tables::Cast cast)
        {
            switch (cast)
            {
                case tables::Cast::Sign8: return uint32_t(int32_t(int8_t(raw & 0xFF)));
                case tables::Cast::Sign16: return uint32_t(int32_t(int16_t(raw & 0xFFFF)));
                case tables::Cast::Copy: break;
            }
            return raw;
        }

        /// Every bound string packed once into one block shaped as the client's: "" first, each text once.
        bool PackStrings(uint8_t* records, uint32_t rows, const TableBinding& binding, const char* file, int32_t line,
                         ClientTable const& table, Report& report)
        {
            std::unordered_map<std::string_view, uint32_t> at;
            size_t bytes = 1;
            for (uint32_t r = 0; r < rows; ++r)
                for (const Bound& b : binding.bound)
                    if (b.kind == Kind::String)
                    {
                        const char* text = *reinterpret_cast<const char**>(records + size_t(r) * binding.recordSize + b.offset);
                        if (*text && at.emplace(text, uint32_t(bytes)).second)
                            bytes += std::strlen(text) + 1;
                    }
            char* block = static_cast<char*>(Alloc(bytes, file, line));
            if (!block)
                return false;
            block[0] = 0;
            for (const auto& [text, offset] : at)
                std::memcpy(block + offset, text.data(), text.size() + 1);
            for (uint32_t r = 0; r < rows; ++r)
                for (const Bound& b : binding.bound)
                    if (b.kind == Kind::String)
                    {
                        auto& slot = *reinterpret_cast<const char**>(records + size_t(r) * binding.recordSize + b.offset);
                        slot = *slot ? block + at.find(slot)->second : block;
                    }
            *table.strings = block;
            report.stringBytes = bytes;
            return true;
        }
    }

    void SetLog(LogFn log)
    {
        g_log = log;
    }

    Outcome LoadNative(const TableBinding& binding, const ClientTable& table, const char* file, int32_t line,
                       Report& report)
    {
        report = Report{};
        size_t size = 0;
        bool absent = false;
        uint8_t* bytes = ReadFile(binding.file, size, absent);
        if (absent)
            return report.outcome = Outcome::NoFile;
        report.outcome = Outcome::Refused;
        report.fileBytes = size;
        uint8_t* records = nullptr;
        const bool ok = [&] {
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

            uint32_t decoded = 0;
            for (const Section& s : sections)
                decoded += s.skipped ? 0 : s.count;
            std::unordered_map<uint32_t, uint32_t> firstById;   // a copy takes the first row of its source id
            const uint32_t rows = decoded + static_cast<uint32_t>(copies.size());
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
                            if (b.kind == Kind::String)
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
            for (uint32_t r = 0; r < rows; ++r)
                for (size_t u = 0; u < 8; ++u)
                    report.untranslated[u] += (carried[r] >> u) & 1u;
            report.copies = static_cast<uint32_t>(copies.size());
            report.rows = rows;
            return PackStrings(records, rows, binding, file, line, table, report) ||
                   Fail(report, "no memory for the strings");
        }();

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
                std::memcpy(&id, records + size_t(r) * binding.recordSize, 4);
                return id;
            };
            for (uint32_t r = 0; r < rows; ++r)
            {
                *table.maxID = idOf(r) > *table.maxID ? idOf(r) : *table.maxID;
                *table.minID = idOf(r) < *table.minID ? idOf(r) : *table.minID;
            }
            const size_t slots = size_t(*table.maxID - *table.minID + 1);
            void** byId = static_cast<void**>(Alloc(slots * sizeof(void*), kIndexFile, kIndexLine));
            std::memset(byId, 0, slots * sizeof(void*));
            for (uint32_t r = 0; r < rows; ++r)
                byId[idOf(r) - *table.minID] = records + size_t(r) * binding.recordSize;
            *table.records = records;
            *table.recordsById = byId;
            *table.loaded = 1;
            report.recordBytes = size_t(binding.recordSize) * rows;
            report.byIdBytes = slots * sizeof(void*);
        }
        report.peakBytes = report.fileBytes + report.recordBytes + report.byIdBytes + report.stringBytes;
        Free(bytes);
        if (g_log)
        {
            char text[512];
            int n = std::snprintf(text, sizeof text, "%s: %u rows from %s (%u copies, %u encrypted sections, %u rows "
                                  "under a key left out); kept %zu bytes", binding.table, rows, binding.file,
                                  report.copies, report.encryptedSections, report.encryptedSkipped,
                                  report.recordBytes + report.byIdBytes + report.stringBytes);
            for (size_t u = 0; u < binding.untranslated.size() && u < 8 && n > 0 && size_t(n) < sizeof text; ++u)
                n += std::snprintf(text + n, sizeof text - n, "%s %s not carried in %u rows", u ? "," : ";",
                                   binding.untranslated[u].column, report.untranslated[u]);
            g_log(false, text);
        }
        return report.outcome = Outcome::Loaded;
    }
}
