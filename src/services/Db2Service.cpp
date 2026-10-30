// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.db2: declared tables for other extensions, as opaque table and row handles.

#include "Services.hpp"

#include "api/Db2Api.h"
#include "table/Db2Table.hpp"

#include "wxl/Service.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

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

        void* __cdecl Load(const WXL_Db2Definition* definition, char* errorBuf, size_t errorBufSize)
        {
            if (!definition)
            {
                if (errorBuf && errorBufSize) std::snprintf(errorBuf, errorBufSize, "DB2: null definition");
                return nullptr;
            }

            std::vector<Field> fields(definition->fieldCount);
            for (uint32_t i = 0; i < definition->fieldCount; ++i)
                fields[i] = Field{ definition->fields[i].name, definition->fields[i].elements };
            std::vector<Relation> relations(definition->relationCount);
            for (uint32_t i = 0; i < definition->relationCount; ++i) relations[i] = ToRelation(definition->relations[i]);

            const Definition def{
                OrEmpty(definition->name), OrEmpty(definition->filename), definition->layoutHash,
                fields, relations, definition->required != 0,
            };
            auto* table = new Table();
            std::string error;
            if (table->Load(def, &error)) return table;
            delete table;
            WriteError(errorBuf, errorBufSize, error.c_str());
            return nullptr;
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
            &Load, &Release, &RowCount, &RowAt, &FindRow, &RowId, &RowParentId,
            &Value, &FieldIndex, &ElementCount, &RelationKey, &LayoutHash, &TableHash, &String,
        };
    }

    void PublishDb2() { wxl::Publish("wxl.db2", WXL_DB2_API_VERSION, &g_api); }
}
