// SPDX-License-Identifier: GPL-3.0-or-later
// FindBy and FindAllBy on a table of the test's own, outside the catalogue, whose rows the test controls: the first row
// in file order holding a value, every row holding it, each filled up to structSize, and the parent field's children.

#include "TableApiHelpers.hpp"

#include "services/TableApi.hpp"

#include <wxl/Db2.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>

/// A table of the test's own: a parent field and two lookups, as the generator writes them.
extern "C"
{
    typedef struct WXL_TestFindRow
    {
        uint32_t structSize;
        uint32_t id;
        uint32_t group;
        uint32_t code;
        uint32_t link;
    } WXL_TestFindRow;

    typedef struct WXL_TestFindApi
    {
        uint32_t structSize;
        uint32_t apiVersion;
        int(__cdecl* Status)(void);
        uint32_t(__cdecl* Count)(void);
        int(__cdecl* At)(uint32_t index, WXL_TestFindRow* out);
        int(__cdecl* Find)(uint32_t id, WXL_TestFindRow* out);
        void(__cdecl* Prefetch)(void);
        uint32_t(__cdecl* ChildCount)(uint32_t parentId);
        int(__cdecl* ChildAt)(uint32_t parentId, uint32_t index, WXL_TestFindRow* out);
        int(__cdecl* FindByCode)(uint32_t value, WXL_TestFindRow* out);
        uint32_t(__cdecl* FindAllByCode)(uint32_t value, WXL_TestFindRow* out, uint32_t capacity);
        int(__cdecl* FindByLink)(uint32_t value, WXL_TestFindRow* out);
        uint32_t(__cdecl* FindAllByLink)(uint32_t value, WXL_TestFindRow* out, uint32_t capacity);
    } WXL_TestFindApi;
}

template <>
struct wxl::Db2TableTraits<WXL_TestFindApi>
{
    using Table = WXL_TestFindApi;
    using Row = WXL_TestFindRow;
    static constexpr const char* kName = "TableApiFind";
    static constexpr uint32_t kId = 60010;
    static constexpr uint32_t kVersion = 2;
};

namespace table_api_test
{
    namespace
    {
        constexpr Field kFindFields[] = { { "Group" }, { "Code" }, { "Link" } };
        constexpr Definition kFindDefinition{ "tableapifind", "tableapifind.db2", 0, kFindFields };
        constexpr catalog::Column kFindColumns[] = {
            { 1, 1, catalog::Kind::Value, offsetof(WXL_TestFindRow, code) },
            { 2, 1, catalog::Kind::Value, offsetof(WXL_TestFindRow, link) },
        };
        constexpr catalog::Lookup kFindLookups[] = { { "Code", 1 }, { "Link", 2 } };
        constexpr catalog::Entry kFindEntry{ 60010, "TableApiFind", 2, &kFindDefinition, sizeof(WXL_TestFindRow), kFindColumns,
                                             { true, RelationSource::Field, 0, offsetof(WXL_TestFindRow, group) }, kFindLookups };
    }

    void CheckLookups(const fs::path& folder)
    {
        // Rows in file order, not id order: the first row holding a value is the first in the file.
        const uint32_t ids[] = { 4, 1, 5, 2, 6, 3 }, group[] = { 10, 20, 10, 30, 20, 10 };
        const uint32_t code[] = { 5, 7, 5, 9, 7, 5 }, link[] = { 1, 2, 3, 4, 5, 6 };
        test::wdc5w::Section section;
        for (size_t i = 0; i < 6; ++i) section.rows.push_back({ ids[i], { group[i], code[i], link[i] }, {} });
        WriteBytes(folder, "tableapifind.db2", test::wdc5w::Write(0, { 1, 1, 1 }, { 32, 32, 32 }, { section }));

        const WXL_TestFindApi& api = TableApi<&kFindEntry, WXL_TestFindApi>::Get();
        WXL_TestFindRow row = Fresh<WXL_TestFindRow>();
        Check(api.structSize == sizeof api && api.apiVersion == 2 && api.Status() == 1 && api.Count() == 6, "a table with lookups: loaded, 6 rows");
        Check(api.FindByCode(5, &row) == 1 && row.id == 4 && row.code == 5 && row.link == 1 && row.group == 10,
              "FindByCode: the first row in file order holding the value");
        Check(api.FindByCode(7, &row) == 1 && row.id == 1 && api.FindByCode(9, &row) == 1 && row.id == 2, "FindByCode of other values");
        row = Fresh<WXL_TestFindRow>();
        Check(api.FindByCode(8, &row) == 0 && Untouched(&row.id, sizeof row - sizeof row.structSize), "FindByCode of a value no row holds: 0 and the row untouched");
        Check(api.FindByLink(6, &row) == 1 && row.id == 3 && api.FindByLink(1, &row) == 1 && row.id == 4 && api.FindByLink(7, nullptr) == 0,
              "FindByLink: the second lookup is its own");
        Check(api.ChildCount(10) == 3 && api.ChildCount(20) == 2 && api.ChildCount(30) == 1 && api.ChildCount(40) == 0, "ChildCount by the parent field");
        bool order = api.ChildAt(10, 0, &row) == 1 && row.id == 4 && api.ChildAt(10, 1, &row) == 1 && row.id == 5 &&
                     api.ChildAt(10, 2, &row) == 1 && row.id == 3 && api.ChildAt(20, 1, &row) == 1 && row.id == 6;
        Check(order && api.ChildAt(10, 3, &row) == 0, "ChildAt in file order");
        row = Fresh<WXL_TestFindRow>();
        row.structSize = offsetof(WXL_TestFindRow, code);
        Check(api.FindByLink(2, &row) == 1 && row.id == 1 && row.group == 20 && Untouched(&row.code, 2 * sizeof(uint32_t)),
              "a lookup fills at most structSize bytes too");

        // FindAllBy: the count of every row holding the value, the first `capacity` of them in file order.
        WXL_TestFindRow rows[4];
        const auto wipeRows = [&rows] { for (WXL_TestFindRow& each : rows) Wipe(each); rows[0].structSize = sizeof(WXL_TestFindRow); };
        wipeRows();
        Check(api.FindAllByCode(5, nullptr, 0) == 3 && api.FindAllByCode(7, rows, 0) == 2 && Untouched(&rows[0].id, sizeof rows - sizeof(uint32_t)),
              "FindAllByCode with capacity 0: the count, nothing written");
        Check(api.FindAllByCode(5, rows, 4) == 3 && rows[0].id == 4 && rows[1].id == 5 && rows[2].id == 3 && rows[2].structSize == sizeof(WXL_TestFindRow) &&
                  rows[2].group == 10 && rows[2].code == 5 && rows[2].link == 6 && Untouched(&rows[3], sizeof rows[3]),
              "FindAllByCode: every row in file order, each filled whole, the rest untouched");
        wipeRows();
        Check(api.FindAllByCode(5, rows, 2) == 3 && rows[0].id == 4 && rows[1].id == 5 && rows[1].link == 3 && Untouched(&rows[2], 2 * sizeof rows[2]),
              "FindAllByCode with less room than rows: the first ones, the count of all");
        wipeRows();
        Check(api.FindAllByCode(8, rows, 4) == 0 && api.FindAllByLink(7, rows, 4) == 0 && Untouched(&rows[0].id, sizeof rows - sizeof(uint32_t)),
              "FindAllBy of a value no row holds: 0 and the rows untouched");
        Check(api.FindAllByLink(6, rows, 4) == 1 && rows[0].id == 3 && Untouched(&rows[1], 3 * sizeof rows[1]), "FindAllByLink: the second lookup is its own");
        // The rows lie out[0].structSize bytes apart: 12 here, each the id and the parent only.
        uint32_t words[8];
        std::memset(words, 0xCD, sizeof words);
        words[0] = offsetof(WXL_TestFindRow, code);
        Check(api.FindAllByCode(7, reinterpret_cast<WXL_TestFindRow*>(words), 2) == 2 && words[1] == 1 && words[2] == 20 && words[3] == 12 &&
                  words[4] == 6 && words[5] == 20 && Untouched(&words[6], 2 * sizeof(uint32_t)),
              "FindAllBy rows lie structSize bytes apart, each with that structSize");
    }
}
