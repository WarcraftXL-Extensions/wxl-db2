// SPDX-License-Identifier: GPL-3.0-or-later
// A retail table bound to a client record: which column fills which field, as tools/bindings writes it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace wxl_db2::tables
{
    /// What a bound field holds: the row's id, a 32-bit value, a string the client keeps a pointer to, or the
    /// path of a FileDataID column (a string, its name given by the content packs' listfiles).
    enum class Kind : uint8_t
    {
        Id,
        Int,
        Float,
        String,
        FileName,
    };

    /// Whether a field of this kind is a pointer into the table's string block.
    constexpr bool IsText(Kind kind) { return kind == Kind::String || kind == Kind::FileName; }

    /// How a column's stored bits become the field's 32 bits.
    enum class Cast : uint8_t
    {
        Copy,
        Sign8,
        Sign16,
        Unsigned8,    // a u8 column: the 32 bits a pallet stores can carry other bits above the 8
        Unsigned16,   // a u16 column, likewise
    };

    /// One field element filled from one element of a physical column.
    struct Bound
    {
        uint16_t offset;
        Kind kind;
        uint16_t field;
        uint16_t element;
        Cast cast;
    };

    /// A column whose ids mean something else in the client: its field keeps the constructor's value.
    struct Untranslated
    {
        uint16_t offset;
        uint16_t field;
        const char* column;
        const char* member;
    };

    /// A FileDataID column whose field holds a path: the id's canonical name (else "fdid\<id>.<extension>"),
    /// relative to `folder` when the client puts that folder in front of the field and the name lies in it.
    struct FileColumn
    {
        uint16_t offset;
        const char* extension;
        const char* folder;      // empty: the whole name
        int16_t column = -1;     // the physical field filling it; -1: whichever fills the offset
        bool baseName = false;   // only the name's last part, without its extension (the client puts a folder of its
                                 // own in front, a model's for a creature skin); an id no table names gives ""
        bool material = false;   // the column holds a MaterialResourcesID: its base texture (TextureFileData); an id no
                                 // table resolves gives ""
        bool overrides = false;  // a later column of the same field: written only where it names a file
    };

    struct TableBinding
    {
        const char* table;
        const char* file;   // the path the client's archives answer
        uint32_t layout;    // the file layout the binding was written for
        uint32_t recordSize;
        std::span<const uint16_t> shapes;
        std::span<const Bound> bound;
        std::span<const Untranslated> untranslated;
        std::span<const FileColumn> files;
        uint16_t idOffset = 0;   // where the client's index reads a record's id: 0, or a generated id's field
        bool retailWins = false; // JoinRows: a retail row replaces the client's row of its id (else the client's stays,
                                 // as AddNative keeps it; AddNative refuses a binding that sets it)
    };
}
