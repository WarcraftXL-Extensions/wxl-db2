// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.db2: the catalogue's tables as typed function tables (Table) and by name as opaque table and row handles (Open).

#include "Db2Entry.hpp"

#include "Guard.hpp"
#include "TableApis.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/gen/Catalog.gen.hpp"
#include "table/Db2Table.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>
#include <utility>

namespace wxl_db2
{
    namespace
    {
        /// What Open hands out: the decoded table, held until Release.
        using Handle = catalog::Held;

        Handle& AsHandle(void* table) { return *static_cast<Handle*>(table); }
        const wdc5::Row& AsRow(const void* row) { return *static_cast<const wdc5::Row*>(row); }

        void WriteError(char* errorBuf, size_t errorBufSize, const std::string& message)
        {
            if (!errorBuf || !errorBufSize) return;
            std::strncpy(errorBuf, message.c_str(), errorBufSize - 1);
            errorBuf[errorBufSize - 1] = '\0';
        }

        char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

        /// Whether `name` (NUL-terminated) is `table` up to the case of ASCII letters.
        bool SameName(std::string_view table, const char* name)
        {
            size_t i = 0;
            for (; i < table.size(); ++i)
                if (!name[i] || Lower(name[i]) != Lower(table[i])) return false;
            return name[i] == '\0';
        }

        /// The catalogue table named `name`, null when there is none.
        const catalog::Entry* FindByName(const char* name)
        {
            if (!name) return nullptr;
            for (const catalog::Entry* entry : catalog::kTables)
                if (SameName(entry->name, name)) return entry;
            return nullptr;
        }

        const void* __cdecl TableOf(uint32_t tableId, uint32_t version) { return FindTableApi(tableId, version); }

        void* __cdecl OpenTable(const char* name, char* errorBuf, size_t errorBufSize)
        {
            // The caller is another module: what the load throws (memory running out) is its error text, not an exception.
            try
            {
                const catalog::Entry* entry = FindByName(name);
                if (!entry)
                {
                    WriteError(errorBuf, errorBufSize, "DB2: " + std::string(name ? name : "") + " is not a table of the catalogue");
                    return nullptr;
                }
                std::string error;
                Handle held = catalog::Hold(*entry, &error);
                if (!held)
                {
                    WriteError(errorBuf, errorBufSize, error.empty() ? "DB2: " + std::string(entry->name) + " is not loaded" : error);
                    return nullptr;
                }
                return new Handle(std::move(held));
            }
            catch (const std::exception& e)
            {
                WriteError(errorBuf, errorBufSize, std::string("DB2: ") + (name ? name : "") + ": " + e.what());
            }
            return nullptr;
        }

        void __cdecl ReleaseTable(void* table) { delete static_cast<Handle*>(table); }

        int __cdecl PrefetchTable(const char* name)
        {
            const catalog::Entry* entry = FindByName(name);
            return entry && catalog::Prefetch(*entry) ? 1 : 0;
        }

        uint32_t __cdecl RowCount(void* table)
        {
            return table ? static_cast<uint32_t>(AsHandle(table)->Rows().size()) : 0;
        }

        const void* __cdecl RowAt(void* table, uint32_t index)
        {
            if (!table) return nullptr;
            const auto& rows = AsHandle(table)->Rows();
            return index < rows.size() ? &rows[index] : nullptr;
        }

        const void* __cdecl FindRow(void* table, uint32_t id) { return table ? AsHandle(table)->Find(id) : nullptr; }
        uint32_t __cdecl RowId(const void* row) { return row ? AsRow(row).id : 0; }
        uint32_t __cdecl RowParentId(const void* row) { return row ? AsRow(row).parentId : 0; }

        uint32_t __cdecl Value(void* table, const void* row, const char* field, uint32_t element)
        {
            return table && row && field ? AsHandle(table)->Value(AsRow(row), field, element) : 0;
        }

        size_t __cdecl FieldIndex(void* table, const char* field)
        {
            return table && field ? AsHandle(table)->FieldIndex(field) : kMissingField;
        }

        size_t __cdecl ElementCount(void* table, const char* field)
        {
            return table && field ? AsHandle(table)->ElementCount(field) : 0;
        }

        uint32_t __cdecl RelationKey(void* table, const void* row, const char* relation)
        {
            return table && row && relation ? AsHandle(table)->RelationKey(AsRow(row), relation) : 0;
        }

        uint32_t __cdecl LayoutHash(void* table) { return table ? AsHandle(table)->LayoutHash() : 0; }
        uint32_t __cdecl TableHash(void* table) { return table ? AsHandle(table)->TableHash() : 0; }

        const char* __cdecl String(void* table, const void* row, const char* field, uint32_t element)
        {
            return table && row && field ? AsHandle(table)->String(AsRow(row), field, element) : nullptr;
        }

        const WXL_Db2Api g_api = {
            sizeof(WXL_Db2Api), WXL_DB2_API_VERSION,
            // The table lookup, the open, the release and the prefetch behind a guarded entry (Guard.hpp). The reads as
            // they are: a held table's reads are noexcept, and a guarded entry's "nothing" would be 0, a field's index
            // for FieldIndex.
            WXL_DB2_ENTRY(TableOf), WXL_DB2_ENTRY(OpenTable), WXL_DB2_ENTRY(ReleaseTable), WXL_DB2_ENTRY(PrefetchTable),
            &RowCount, &RowAt, &FindRow, &RowId, &RowParentId, &Value, &FieldIndex, &ElementCount, &RelationKey,
            &LayoutHash, &TableHash, &String,
        };
    }

    // abi.lock's layout on the 32-bit client: Table follows the version, String is the last entry.
    static_assert(sizeof(void*) != 4 || (sizeof(WXL_Db2Api) == 72 && offsetof(WXL_Db2Api, Table) == 8 &&
                                         offsetof(WXL_Db2Api, String) == 68));

    const WXL_Db2Api& Db2Entry() { return g_api; }
}
