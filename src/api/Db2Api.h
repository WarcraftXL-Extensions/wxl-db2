// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.db2" service: load a declared WDC5 table and read its rows by field name.

#ifndef WXL_DB2_API_H
#define WXL_DB2_API_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Tables and rows are opaque handles: only wxl-db2 dereferences them.

#define WXL_DB2_API_VERSION 1

/// Where a relationship takes its key from.
#define WXL_DB2_RELATION_FIELD     0
#define WXL_DB2_RELATION_ROW_ID    1
#define WXL_DB2_RELATION_PARENT_ID 2

/// One physical WDC field in file order. Arrays use elements > 1.
typedef struct WXL_Db2Field
{
    const char* name;
    uint16_t    elements;
} WXL_Db2Field;

/// One declared relationship to another table.
typedef struct WXL_Db2Relation
{
    const char* name;
    uint32_t    source;       ///< one of WXL_DB2_RELATION_*
    const char* sourceField;  ///< used when source == WXL_DB2_RELATION_FIELD
    uint16_t    sourceElement;
    const char* targetTable;
    const char* targetField;  ///< "@id" when the target uses its row id
} WXL_Db2Relation;

/// One table layout: every physical field in file order. Borrowed only during Load.
typedef struct WXL_Db2Definition
{
    const char*            name;
    const char*            filename;   ///< under DBFilesClient\ unless it names a folder
    uint32_t                layoutHash; ///< 0 accepts any layout
    const WXL_Db2Field*    fields;
    uint32_t                fieldCount;
    const WXL_Db2Relation* relations;
    uint32_t                relationCount;
    int                     required;
} WXL_Db2Definition;

typedef struct WXL_Db2Api
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Reads and decodes the table. @return a handle to Release, or NULL with the reason in errorBuf
    /// (which may be NULL).
    void*(__cdecl* Load)(const WXL_Db2Definition* definition, char* errorBuf, size_t errorBufSize);

    /// Frees a handle from Load.
    void(__cdecl* Release)(void* table);

    /// Row count and row handles by position or id; NULL when absent.
    uint32_t(__cdecl* RowCount)(void* table);
    const void*(__cdecl* RowAt)(void* table, uint32_t index);
    const void*(__cdecl* FindRow)(void* table, uint32_t id);

    uint32_t(__cdecl* RowId)(const void* row);
    uint32_t(__cdecl* RowParentId)(const void* row);

    /// A field's value by declared name; element 0 for scalars, 0 when unknown.
    uint32_t(__cdecl* Value)(void* table, const void* row, const char* field, uint32_t element);
    size_t(__cdecl* FieldIndex)(void* table, const char* field);
    size_t(__cdecl* ElementCount)(void* table, const char* field);

    /// A declared relation's key for one row: a row id for FindRow on the target table.
    uint32_t(__cdecl* RelationKey)(void* table, const void* row, const char* relation);

    uint32_t(__cdecl* LayoutHash)(void* table);
    uint32_t(__cdecl* TableHash)(void* table);

    /// A string field's text by name, valid until Release: "" when the row holds no string, NULL when
    /// the field is unknown or not an uncompressed 32-bit column, or the element or offset is out of range.
    const char*(__cdecl* String)(void* table, const void* row, const char* field, uint32_t element);
} WXL_Db2Api;

#ifdef __cplusplus
}
#endif

#endif // WXL_DB2_API_H
