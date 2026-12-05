// SPDX-License-Identifier: GPL-3.0-or-later
// What the table API tests share: made-up WDC5 files of catalogue tables written as loose DBFilesClient\ files, row
// structs wiped and read back, the wxl.db2 service, and the checks each file of the test holds.

#pragma once

#include "catalog/gen/Catalog.gen.hpp"
#include "services/Db2Entry.hpp"

#include "Check.hpp"
#include "Wdc5Writer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace table_api_test
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    /// One row of a made-up file: its id and its parent (the relationship block's, or the parent field's).
    struct Spec
    {
        uint32_t id = 0;
        uint32_t parent = 0;
    };

    /// What the file holds in physical field `field`, element `element` of row `spec`: a value of its own, the parent's key
    /// in a parent field.
    inline uint32_t ValueOf(const catalog::Entry& entry, size_t field, size_t element, const Spec& spec)
    {
        if (entry.parent.present && entry.parent.source == RelationSource::Field && field == entry.parent.field && element == 0)
            return spec.parent;
        return static_cast<uint32_t>(field * 1000 + spec.id * 10 + element);
    }

    /// The text of a string element: empty for the ids that are multiples of 4.
    inline std::string TextOf(const catalog::Entry& entry, size_t field, size_t element, uint32_t id)
    {
        if (id % 4 == 0) return {};
        return std::string(entry.definition->fields[field].name) + "#" + std::to_string(id) + "/" + std::to_string(element);
    }

    inline bool IsText(const catalog::Entry& entry, size_t field)
    {
        for (const catalog::Column& column : entry.columns)
            if (column.field == field && (column.kind == catalog::Kind::String || column.kind == catalog::Kind::SparseString)) return true;
        return false;
    }

    inline void WriteBytes(const fs::path& folder, std::string_view filename, const std::vector<uint8_t>& bytes)
    {
        std::string name(filename);
        if (name.find('\\') == std::string::npos) name.insert(0, "DBFilesClient\\");
        std::replace(name.begin(), name.end(), '\\', '/');
        std::ofstream out(folder / name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    }

    /// The file of `entry` with `specs` as its rows, in that order, every field 32 bits wide.
    inline void WriteTable(const fs::path& folder, const catalog::Entry& entry, const std::vector<Spec>& specs)
    {
        std::vector<uint16_t> shapes;
        for (const Field& field : entry.definition->fields) shapes.push_back(std::max<uint16_t>(1, field.elements));
        const std::vector<uint8_t> widths(shapes.size(), 32);

        test::wdc5w::Section section;
        for (const Spec& spec : specs)
        {
            test::wdc5w::Row row;
            row.id = spec.id;
            if (entry.parent.present && entry.parent.source == RelationSource::ParentId) row.parent = spec.parent;
            size_t flat = 0;
            for (size_t field = 0; field < shapes.size(); ++field)
                for (size_t element = 0; element < shapes[field]; ++element, ++flat)
                {
                    row.values.push_back(ValueOf(entry, field, element, spec));
                    if (IsText(entry, field)) row.texts[flat] = TextOf(entry, field, element, spec.id);
                }
            section.rows.push_back(row);
        }
        WriteBytes(folder, entry.definition->filename, test::wdc5w::Write(entry.definition->layoutHash, shapes, widths, { section }));
    }

    template <class Row>
    void Wipe(Row& row)
    {
        std::memset(&row, 0xCD, sizeof row);
    }

    inline bool Untouched(const void* from, size_t bytes)
    {
        const unsigned char* p = static_cast<const unsigned char*>(from);
        return std::all_of(p, p + bytes, [](unsigned char c) { return c == 0xCD; });
    }

    template <class Row>
    Row Fresh()
    {
        Row row;
        Wipe(row);
        row.structSize = sizeof(Row);
        return row;
    }

    inline bool Same(const char* got, const std::string& want) { return got && want == got; }

    inline const WXL_Db2Api& Service() { return Db2Entry(); }

    /// Each catalogue table's typed API from Table() (TableApiTyped.cpp).
    void CheckPlain(const fs::path& folder);
    void CheckRelationshipParent(const fs::path& folder);
    void CheckFieldParent(const fs::path& folder);
    void CheckArraysAndStrings(const fs::path& folder);
    void CheckTruncation();
    void CheckRefused(const fs::path& folder);
    void CheckSparse(const fs::path& folder);

    /// FindBy and FindAllBy on a table of the test's own (TableApiLookups.cpp).
    void CheckLookups(const fs::path& folder);

    /// The calls by name: Open() and Prefetch() (TableApiOpen.cpp).
    void CheckOpen(const fs::path& folder);
}
