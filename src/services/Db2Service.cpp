// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.db2: declared tables for other extensions, as opaque table and row handles.

#include "Services.hpp"

#include "Guard.hpp"
#include "api/Db2Api.h"
#include "table/Db2Table.hpp"

#include "api/Services.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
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

        Relation ToRelation(const WXL_Db2Relation& r)
        {
            return { r.name,
                     static_cast<RelationSource>(r.source),
                     OrEmpty(r.sourceField),
                     r.sourceElement,
                     OrEmpty(r.targetTable),
                     r.targetField ? r.targetField : "@id" };
        }

        void* LoadTable(const WXL_Db2Definition* definition, const uint8_t* fieldKinds, char* errorBuf, size_t errorBufSize)
        {
            if (!definition)
            {
                if (errorBuf && errorBufSize) std::snprintf(errorBuf, errorBufSize, "DB2: null definition");
                return nullptr;
            }

            // The caller is another module: what the load throws (memory running out) is its error text, not an exception.
            try
            {
                std::vector<Field> fields(definition->fieldCount);
                for (uint32_t i = 0; i < definition->fieldCount; ++i)
                {
                    const uint8_t kind = fieldKinds ? fieldKinds[i] : WXL_DB2_FIELD_VALUE;
                    if (kind != WXL_DB2_FIELD_VALUE && kind != WXL_DB2_FIELD_STRING)
                    {
                        if (errorBuf && errorBufSize)
                            std::snprintf(errorBuf, errorBufSize, "DB2: %s: field %u has an unknown kind %u",
                                          OrEmpty(definition->filename), i, kind);
                        return nullptr;
                    }
                    fields[i] = Field{ definition->fields[i].name, definition->fields[i].elements,
                                       kind == WXL_DB2_FIELD_STRING };
                }
                std::vector<Relation> relations(definition->relationCount);
                for (uint32_t i = 0; i < definition->relationCount; ++i) relations[i] = ToRelation(definition->relations[i]);

                const Definition def{
                    OrEmpty(definition->name), OrEmpty(definition->filename), definition->layoutHash,
                    fields, relations, definition->required != 0,
                };
                auto table = std::make_unique<Table>();
                std::string error;
                if (table->Load(def, &error)) return table.release();
                WriteError(errorBuf, errorBufSize, error.c_str());
            }
            catch (const std::exception& e)
            {
                if (errorBuf && errorBufSize)
                    std::snprintf(errorBuf, errorBufSize, "DB2: %s: %s", OrEmpty(definition->filename), e.what());
            }
            return nullptr;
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
            WXL_DB2_ENTRY(LoadWithKinds),
        };
    }

    // abi.lock's layout on the 32-bit client: version 2 appends LoadWithKinds after String.
    static_assert(sizeof(void*) != 4 || (sizeof(WXL_Db2Api) == 68 && offsetof(WXL_Db2Api, LoadWithKinds) == 64));

    void PublishDb2() { Publish<WXL_Db2Api>(&g_api); }
}
