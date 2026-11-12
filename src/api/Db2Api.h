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

#define WXL_DB2_API_VERSION 3

/// Where a relationship takes its key from.
#define WXL_DB2_RELATION_FIELD     0
#define WXL_DB2_RELATION_ROW_ID    1
#define WXL_DB2_RELATION_PARENT_ID 2

/// A field's kind (version 2, LoadWithKinds).
#define WXL_DB2_FIELD_VALUE  0 ///< numbers (in a table that is not sparse, a string field reads as one too)
#define WXL_DB2_FIELD_STRING 1 ///< strings: a sparse table's are inline in its records and read only declared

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

    /// Version 2. Load, with each field's kind: fieldKinds[i], a WXL_DB2_FIELD_*, for definition->fields[i] (NULL:
    /// every field a value). A sparse table (records reached through an offset map, strings inline, e.g. Spell.db2,
    /// ItemSparse.db2) reads only with its string fields named; String then reads them, and Value gives a string
    /// field's place in the table's text. Its sections under an encryption key are left out (no key is known). Other
    /// tables read as Load reads them.
    void*(__cdecl* LoadWithKinds)(const WXL_Db2Definition* definition, const uint8_t* fieldKinds, char* errorBuf,
                                  size_t errorBufSize);

    /// Version 3. Reads the table's file now (the locale's file first, as Load does) and decodes it on a thread of its own, then returns:
    /// the decoding of a large table (Spell.db2, SpellMisc.db2: 420 000 rows, a second or more) no longer stops the frame that needs it.
    /// The next Load or LoadWithKinds of the same file, fields, kinds, layout and relations takes that table, waiting for the thread if it
    /// has not finished; a decoding that failed is done again by that Load, which then says why. fieldKinds as LoadWithKinds (NULL: every
    /// field a value). Call it from the client's main thread, as Load. @return 1 when the reading started now or earlier, 0 when the
    /// definition is refused or the file cannot be read.
    int(__cdecl* Prefetch)(const WXL_Db2Definition* definition, const uint8_t* fieldKinds);
} WXL_Db2Api;

#ifdef __cplusplus
}
#endif

#endif // WXL_DB2_API_H
