// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.db2: declared tables for other extensions, as opaque table and row handles.

#include "Services.hpp"

#include "Guard.hpp"
#include "api/Db2Api.h"
#include "table/Db2Table.hpp"
#include "table/TableLocale.hpp"

#include "api/Services.hpp"

#include <wxl/Log.hpp>

#include <windows.h>

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using namespace wxl;

namespace wxl_db2
{
    namespace
    {
        Table* AsTable(void* table) { return static_cast<Table*>(table); }
        const wdc5::Row& AsRow(const void* row) { return *static_cast<const wdc5::Row*>(row); }
        const char* OrEmpty(const char* s) { return s ? s : ""; }

        void WriteError(char* errorBuf, size_t errorBufSize, const char* message)
        {
            if (!errorBuf || !errorBufSize) return;
            std::strncpy(errorBuf, message, errorBufSize - 1);
            errorBuf[errorBufSize - 1] = '\0';
        }

        /// A definition with its own copy of every name (a table decoded on a thread of its own binds it after the caller's has gone),
        /// and the key of the table it reads: its file, layout, fields with their kinds, relations.
        struct OwnedDefinition
        {
            std::deque<std::string> names; // the string_views below point into it
            std::vector<Field>      fields;
            std::vector<Relation>   relations;
            std::string_view        name, filename;
            uint32_t                layoutHash = 0;
            bool                    required   = true;
            std::string             key;

            Definition View() const { return { name, filename, layoutHash, fields, relations, required }; }
            std::string_view Keep(const char* text) { return names.emplace_back(OrEmpty(text)); }
        };

        bool Own(const WXL_Db2Definition* definition, const uint8_t* fieldKinds, OwnedDefinition& out, char* errorBuf, size_t errorBufSize)
        {
            if (!definition)
            {
                if (errorBuf && errorBufSize) std::snprintf(errorBuf, errorBufSize, "DB2: null definition");
                return false;
            }
            out.name       = out.Keep(definition->name);
            out.filename   = out.Keep(definition->filename);
            out.layoutHash = definition->layoutHash;
            out.required   = definition->required != 0;
            out.key        = std::string(out.filename) + "|" + std::to_string(out.layoutHash) + "|" + (out.required ? "1" : "0");
            out.fields.resize(definition->fieldCount);
            for (uint32_t i = 0; i < definition->fieldCount; ++i)
            {
                const uint8_t kind = fieldKinds ? fieldKinds[i] : WXL_DB2_FIELD_VALUE;
                if (kind != WXL_DB2_FIELD_VALUE && kind != WXL_DB2_FIELD_STRING)
                {
                    if (errorBuf && errorBufSize)
                        std::snprintf(errorBuf, errorBufSize, "DB2: %s: field %u has an unknown kind %u", OrEmpty(definition->filename), i, kind);
                    return false;
                }
                out.fields[i] = Field{ out.Keep(definition->fields[i].name), definition->fields[i].elements, kind == WXL_DB2_FIELD_STRING };
                out.key += "|" + std::string(out.fields[i].name) + ":" + std::to_string(out.fields[i].elements) + ":" + std::to_string(kind);
            }
            out.relations.resize(definition->relationCount);
            for (uint32_t i = 0; i < definition->relationCount; ++i)
            {
                const WXL_Db2Relation& r = definition->relations[i];
                Relation& relation       = out.relations[i];
                relation.name            = out.Keep(r.name);
                relation.source          = static_cast<RelationSource>(r.source);
                relation.sourceField     = out.Keep(r.sourceField);
                relation.sourceElement   = r.sourceElement;
                relation.targetTable     = out.Keep(r.targetTable);
                relation.targetField     = r.targetField ? out.Keep(r.targetField) : std::string_view("@id");
                out.key += "|r" + std::string(relation.name) + ":" + std::to_string(r.source) + ":" + std::string(relation.sourceField) + ":" +
                           std::to_string(r.sourceElement) + ":" + std::string(relation.targetTable) + ":" + std::string(relation.targetField);
            }
            return true;
        }

        double Milliseconds()
        {
            static LARGE_INTEGER frequency{};
            if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            return double(now.QuadPart) * 1000.0 / double(frequency.QuadPart);
        }

        /// A table whose file Prefetch read, decoded on a thread of its own. Only the main thread touches the map; the thread reads
        /// `definition` and `bytes`, and writes `decodeMs` before its result is ready.
        struct Pending
        {
            std::unique_ptr<OwnedDefinition>    definition;
            std::vector<uint8_t>                bytes;
            std::string                         path, why;
            bool                                localized = false;
            double                              started = 0, decodeMs = 0;
            std::future<std::unique_ptr<Table>> table;
        };
        std::unordered_map<std::string, std::unique_ptr<Pending>>& PendingTables()
        {
            static std::unordered_map<std::string, std::unique_ptr<Pending>> pending;
            return pending;
        }

        /// The table Prefetch decoded for this key, waited for; null when there is none or its decoding failed (Load then reads it again).
        Table* TakePrefetched(const OwnedDefinition& owned)
        {
            auto& pending = PendingTables();
            const auto found = pending.find(owned.key);
            if (found == pending.end()) return nullptr;
            const std::unique_ptr<Pending> entry = std::move(found->second);
            pending.erase(found);
            const double asked = Milliseconds();
            std::unique_ptr<Table> table;
            try
            {
                table = entry->table.get();
            }
            catch (...)
            {
            }
            const double waited = Milliseconds() - asked;
            if (!table)
            {
                wxl::Log::Warn("db2: {} was not decoded on its own thread: read again now", entry->path);
                return nullptr;
            }
            if (entry->localized) locale::Note(entry->path, true, {});
            else if (!locale::Current().empty()) locale::Note(entry->path, false, entry->why);
            // What the table holds in memory for the rest of the session (a 32-bit client's address space is counted): its own vectors.
            const wdc5::Footprint bytes = table->Measure();
            wxl::Log::Info("db2: {} decoded on a thread of its own in {:.0f} ms ({} rows); asked for {:.0f} ms after its file was read, "
                           "{:.1f} ms waited; {:.1f} MiB held (rows {:.1f}, values {:.1f}, strings {:.1f}, id index {:.1f}, layout {:.2f})",
                           entry->path, entry->decodeMs, table->Rows().size(), asked - entry->started, waited, bytes.Total() / 1048576.0,
                           bytes.rowBytes / 1048576.0, bytes.valueBytes / 1048576.0, bytes.stringBytes / 1048576.0,
                           bytes.indexBytes / 1048576.0, bytes.metaBytes / 1048576.0);
            return table.release();
        }

        void* LoadTable(const WXL_Db2Definition* definition, const uint8_t* fieldKinds, char* errorBuf, size_t errorBufSize)
        {
            // The caller is another module: what the load throws (memory running out) is its error text, not an exception.
            try
            {
                OwnedDefinition owned;
                if (!Own(definition, fieldKinds, owned, errorBuf, errorBufSize)) return nullptr;
                if (Table* prefetched = TakePrefetched(owned)) return prefetched;
                auto table = std::make_unique<Table>();
                std::string error;
                if (table->Load(owned.View(), &error)) return table.release();
                WriteError(errorBuf, errorBufSize, error.c_str());
            }
            catch (const std::exception& e)
            {
                if (errorBuf && errorBufSize)
                    std::snprintf(errorBuf, errorBufSize, "DB2: %s: %s", definition ? OrEmpty(definition->filename) : "", e.what());
            }
            return nullptr;
        }

        int __cdecl Prefetch(const WXL_Db2Definition* definition, const uint8_t* fieldKinds)
        {
            auto owned = std::make_unique<OwnedDefinition>();
            if (!Own(definition, fieldKinds, *owned, nullptr, 0)) return 0;
            auto& pending = PendingTables();
            if (pending.count(owned->key)) return 1;
            auto entry = std::make_unique<Pending>();
            if (!ReadTableBytes(owned->filename, entry->bytes, entry->path, entry->localized, entry->why)) return 0;
            entry->definition = std::move(owned);
            entry->started    = Milliseconds();
            Pending* const raw = entry.get();
            raw->table = std::async(std::launch::async, [raw]() -> std::unique_ptr<Table> {
                const double start = Milliseconds();
                std::unique_ptr<Table> table;
                try
                {
                    table = std::make_unique<Table>();
                    std::string error;
                    if (!table->LoadBytes(raw->definition->View(), raw->bytes.data(), raw->bytes.size(), &error)) table.reset();
                }
                catch (...)
                {
                    table.reset();
                }
                std::vector<uint8_t>().swap(raw->bytes); // the decoded table holds its own copy of what it keeps
                raw->decodeMs = Milliseconds() - start;
                return table;
            });
            const std::string key = raw->definition->key;
            pending.emplace(key, std::move(entry));
            return 1;
        }

        void* __cdecl Load(const WXL_Db2Definition* definition, char* errorBuf, size_t errorBufSize)
        {
            return LoadTable(definition, nullptr, errorBuf, errorBufSize);
        }

        void* __cdecl LoadWithKinds(const WXL_Db2Definition* definition, const uint8_t* fieldKinds, char* errorBuf,
                                    size_t errorBufSize)
        {
            return LoadTable(definition, fieldKinds, errorBuf, errorBufSize);
        }

        void __cdecl Release(void* table) { delete AsTable(table); }

        uint32_t __cdecl RowCount(void* table)
        {
            return table ? static_cast<uint32_t>(AsTable(table)->Rows().size()) : 0;
        }

        const void* __cdecl RowAt(void* table, uint32_t index)
        {
            if (!table) return nullptr;
            const auto& rows = AsTable(table)->Rows();
            return index < rows.size() ? &rows[index] : nullptr;
        }

        const void* __cdecl FindRow(void* table, uint32_t id) { return table ? AsTable(table)->Find(id) : nullptr; }
        uint32_t __cdecl RowId(const void* row) { return row ? AsRow(row).id : 0; }
        uint32_t __cdecl RowParentId(const void* row) { return row ? AsRow(row).parentId : 0; }

        uint32_t __cdecl Value(void* table, const void* row, const char* field, uint32_t element)
        {
            return table && row && field ? AsTable(table)->Value(AsRow(row), field, element) : 0;
        }

        size_t __cdecl FieldIndex(void* table, const char* field)
        {
            return table && field ? AsTable(table)->FieldIndex(field) : kMissingField;
        }

        size_t __cdecl ElementCount(void* table, const char* field)
        {
            return table && field ? AsTable(table)->ElementCount(field) : 0;
        }

        uint32_t __cdecl RelationKey(void* table, const void* row, const char* relation)
        {
            return table && row && relation ? AsTable(table)->RelationKey(AsRow(row), relation) : 0;
        }

        uint32_t __cdecl LayoutHash(void* table) { return table ? AsTable(table)->LayoutHash() : 0; }
        uint32_t __cdecl TableHash(void* table) { return table ? AsTable(table)->TableHash() : 0; }

        const char* __cdecl String(void* table, const void* row, const char* field, uint32_t element)
        {
            return table && row && field ? AsTable(table)->String(AsRow(row), field, element) : nullptr;
        }

        const WXL_Db2Api g_api = {
            sizeof(WXL_Db2Api), WXL_DB2_API_VERSION,
            // The load and the release behind a guarded entry (Guard.hpp). The reads as they are: a loaded table's
            // reads are noexcept, and a guarded entry's "nothing" would be 0, a field's index for FieldIndex.
            WXL_DB2_ENTRY(Load), WXL_DB2_ENTRY(Release), &RowCount, &RowAt, &FindRow, &RowId, &RowParentId,
            &Value, &FieldIndex, &ElementCount, &RelationKey, &LayoutHash, &TableHash, &String,
            WXL_DB2_ENTRY(LoadWithKinds), WXL_DB2_ENTRY(Prefetch),
        };
    }

    // abi.lock's layout on the 32-bit client: version 2 appends LoadWithKinds after String, version 3 Prefetch after it.
    static_assert(sizeof(void*) != 4 || (sizeof(WXL_Db2Api) == 72 && offsetof(WXL_Db2Api, LoadWithKinds) == 64 &&
                                         offsetof(WXL_Db2Api, Prefetch) == 68));

    void PublishDb2() { Publish<WXL_Db2Api>(&g_api); }
}
