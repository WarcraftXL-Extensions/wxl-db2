// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.db2 entry point on made-up WDC5 files of real catalogue tables, written as loose DBFilesClient\ files under a
// temporary folder (the working directory the loose files are read from; the client's locale is off, as in every test):
// Table() hands out each table's typed API (a plain table, a parent from the relationship block, a parent field, arrays
// and strings, a sparse table), whose calls fill at most structSize bytes; Open() reads a table by its catalogue name in
// any case. A table of the test's own, outside the catalogue, covers the FindBy and FindAllBy entries on rows it controls.

#include "api/Db2Tables.hpp"
#include "api/tables/AnimKitSegmentApi.h"
#include "api/tables/AnimationDataApi.h"
#include "api/tables/ChrRacesApi.h"
#include "api/tables/PositionerApi.h"
#include "api/tables/PositionerStateApi.h"
#include "api/tables/SpellItemEnchantmentApi.h"
#include "api/tables/SpellVisualAnimApi.h"
#include "api/tables/SpellVisualEventApi.h"
#include "catalog/gen/Catalog.gen.hpp"
#include "services/Db2Entry.hpp"
#include "services/TableApi.hpp"

#include "Check.hpp"
#include "Wdc5SparseWriter.hpp"
#include "Wdc5Writer.hpp"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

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
struct wxl_db2::TableTraits<WXL_TestFindApi>
{
    using Table = WXL_TestFindApi;
    using Row = WXL_TestFindRow;
    static constexpr const char* kName = "TableApiFind";
    static constexpr uint32_t kId = 60010;
    static constexpr uint32_t kVersion = 2;
};

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    constexpr Field kFindFields[] = { { "Group" }, { "Code" }, { "Link" } };
    constexpr Definition kFindDefinition{ "tableapifind", "tableapifind.db2", 0, kFindFields };
    constexpr catalog::Column kFindColumns[] = {
        { 1, 1, catalog::Kind::Value, offsetof(WXL_TestFindRow, code) },
        { 2, 1, catalog::Kind::Value, offsetof(WXL_TestFindRow, link) },
    };
    constexpr catalog::Lookup kFindLookups[] = { { "Code", 1 }, { "Link", 2 } };
    constexpr catalog::Entry kFindEntry{ 60010, "TableApiFind", 2, &kFindDefinition, sizeof(WXL_TestFindRow), kFindColumns,
                                         { true, RelationSource::Field, 0, offsetof(WXL_TestFindRow, group) }, kFindLookups };

    /// One row of a made-up file: its id and its parent (the relationship block's, or the parent field's).
    struct Spec
    {
        uint32_t id = 0;
        uint32_t parent = 0;
    };

    /// What the file holds in physical field `field`, element `element` of row `spec`: a value of its own, the parent's key
    /// in a parent field.
    uint32_t ValueOf(const catalog::Entry& entry, size_t field, size_t element, const Spec& spec)
    {
        if (entry.parent.present && entry.parent.source == RelationSource::Field && field == entry.parent.field && element == 0)
            return spec.parent;
        return static_cast<uint32_t>(field * 1000 + spec.id * 10 + element);
    }

    /// The text of a string element: empty for the ids that are multiples of 4.
    std::string TextOf(const catalog::Entry& entry, size_t field, size_t element, uint32_t id)
    {
        if (id % 4 == 0) return {};
        return std::string(entry.definition->fields[field].name) + "#" + std::to_string(id) + "/" + std::to_string(element);
    }

    bool IsText(const catalog::Entry& entry, size_t field)
    {
        for (const catalog::Column& column : entry.columns)
            if (column.field == field && (column.kind == catalog::Kind::String || column.kind == catalog::Kind::SparseString)) return true;
        return false;
    }

    void WriteBytes(const fs::path& folder, std::string_view filename, const std::vector<uint8_t>& bytes)
    {
        std::string name(filename);
        if (name.find('\\') == std::string::npos) name.insert(0, "DBFilesClient\\");
        std::replace(name.begin(), name.end(), '\\', '/');
        std::ofstream out(folder / name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    }

    /// The file of `entry` with `specs` as its rows, in that order, every field 32 bits wide.
    void WriteTable(const fs::path& folder, const catalog::Entry& entry, const std::vector<Spec>& specs)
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

    bool Untouched(const void* from, size_t bytes)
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

    uint32_t Bits(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof bits);
        return bits;
    }

    bool Same(const char* got, const std::string& want) { return got && want == got; }

    const WXL_Db2Api& Service() { return Db2Entry(); }

    void CheckTable()
    {
        const WXL_Db2Api& db2 = Service();
        Check(db2.structSize == sizeof(WXL_Db2Api) && db2.apiVersion == WXL_DB2_API_VERSION, "the service's table names its size and version");

        // Every table of the catalogue has its function table, the same at each call, at its own version.
        struct Head
        {
            uint32_t structSize, apiVersion;
            int(__cdecl* Status)(void);
            uint32_t(__cdecl* Count)(void);
        };
        bool all = true, same = true;
        for (const catalog::Entry* entry : catalog::kTables)
        {
            const Head* head = static_cast<const Head*>(db2.Table(entry->id, entry->apiVersion));
            all = all && head && head->apiVersion == entry->apiVersion && head->structSize >= sizeof(Head) && head->Status && head->Count;
            same = same && head == db2.Table(entry->id, entry->apiVersion) && head == db2.Table(entry->id, 1);
        }
        Check(all, "Table() gives every catalogue table's function table at its version");
        Check(same, "it is the same table at each call, whatever lower version is asked");

        using Animation = TableTraits<WXL_Db2AnimationDataApi>;
        Check(db2.Table(0, 1) == nullptr && db2.Table(60000, 1) == nullptr, "Table() refuses an unknown id");
        Check(db2.Table(Animation::kId, Animation::kVersion + 1) == nullptr, "Table() refuses a version above the table's");
        Check(db2.Table(Animation::kId, Animation::kVersion) != nullptr, "Table() gives the table at its own version");

        const Db2Tables tables(&db2);
        Check(tables && tables.Get<WXL_Db2AnimationDataApi>() == db2.Table(Animation::kId, Animation::kVersion),
              "Db2Tables::Get gives the table of its API type");
        Check(!Db2Tables() && Db2Tables().Get<WXL_Db2AnimationDataApi>() == nullptr, "an absent service gives no table");
    }

    void CheckPlain(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kAnimationData;
        WriteTable(folder, entry, { { 7 }, { 3 }, { 5 }, { 1 }, { 9 } });
        const WXL_Db2AnimationDataApi* api = Db2Tables(&Service()).Get<WXL_Db2AnimationDataApi>();
        Check(api && api->Status() == 1 && api->Count() == 5, "a plain table: loaded, 5 rows");
        WXL_Db2AnimationDataRow row = Fresh<WXL_Db2AnimationDataRow>();
        Check(api->At(0, &row) == 1 && row.id == 7 && row.fallback == 70 && row.structSize == sizeof row, "At(0): the first row in file order");
        row = Fresh<WXL_Db2AnimationDataRow>();
        Check(api->At(4, &row) == 1 && row.id == 9 && row.fallback == 90, "At(4): the last row");
        row = Fresh<WXL_Db2AnimationDataRow>();
        Check(api->At(5, &row) == 0 && Untouched(&row.id, sizeof row - sizeof row.structSize), "At past the end: 0 and the row untouched");
        Check(api->Find(5, &row) == 1 && row.id == 5 && row.fallback == 50, "Find(5)");
        row = Fresh<WXL_Db2AnimationDataRow>();
        Check(api->Find(2, &row) == 0 && Untouched(&row.id, sizeof row - sizeof row.structSize), "Find of an absent id: 0 and the row untouched");
        Check(api->At(1, nullptr) == 1 && api->At(9, nullptr) == 0 && api->Find(3, nullptr) == 1 && api->Find(4, nullptr) == 0,
              "a null `out` only answers");
        api->Prefetch();
        Check(api->Count() == 5, "Prefetch of a loaded table changes nothing");
    }

    void CheckRelationshipParent(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kSpellVisualEvent;
        WriteTable(folder, entry, { { 11, 100 }, { 12, 200 }, { 13, 100 }, { 14, 0 }, { 15, 300 }, { 16, 100 } });
        const WXL_Db2SpellVisualEventApi* api = Db2Tables(&Service()).Get<WXL_Db2SpellVisualEventApi>();
        WXL_Db2SpellVisualEventRow row = Fresh<WXL_Db2SpellVisualEventRow>();
        Check(api && api->Status() == 1 && api->Count() == 6, "a parent from the relationship block: loaded, 6 rows");
        Check(api->At(0, &row) == 1 && row.id == 11 && row.spellVisualId == 100 && row.startEvent == 110 && row.targetType == 6110 &&
                  row.spellVisualKitId == 7110,
              "the row holds its parent from the block and its kept fields");
        Check(api->At(3, &row) == 1 && row.id == 14 && row.spellVisualId == 0, "a row the block does not list has parent 0");
        Check(api->ChildCount(100) == 3 && api->ChildCount(200) == 1 && api->ChildCount(300) == 1 && api->ChildCount(999) == 0,
              "ChildCount: the rows of each parent");
        bool order = true;
        const uint32_t expected[] = { 11, 13, 16 };
        for (uint32_t i = 0; i < 3; ++i) order = order && api->ChildAt(100, i, &row) == 1 && row.id == expected[i] && row.spellVisualId == 100;
        Check(order, "ChildAt: the rows of a parent in file order");
        row = Fresh<WXL_Db2SpellVisualEventRow>();
        Check(api->ChildAt(100, 3, &row) == 0 && api->ChildAt(999, 0, &row) == 0 && Untouched(&row.id, sizeof row - sizeof row.structSize),
              "ChildAt past the parent's rows, or of no parent: 0 and the row untouched");
    }

    void CheckFieldParent(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kAnimKitSegment;
        WriteTable(folder, entry, { { 1, 50 }, { 2, 60 }, { 3, 50 }, { 4, 70 }, { 5, 50 } });
        const WXL_Db2AnimKitSegmentApi* api = Db2Tables(&Service()).Get<WXL_Db2AnimKitSegmentApi>();
        WXL_Db2AnimKitSegmentRow row = Fresh<WXL_Db2AnimKitSegmentRow>();
        Check(api && api->Status() == 1 && api->Count() == 5, "a parent field: loaded, 5 rows");
        Check(api->Find(4, &row) == 1 && row.parentAnimKitId == 70 && row.orderIndex == 1040 && row.animId == 2040, "the row holds its parent field and kept fields");
        Check(api->ChildCount(50) == 3 && api->ChildCount(60) == 1 && api->ChildCount(51) == 0, "ChildCount by the parent field");
        Check(api->ChildAt(50, 1, &row) == 1 && row.id == 3 && api->ChildAt(50, 2, &row) == 1 && row.id == 5 && api->ChildAt(50, 3, &row) == 0,
              "ChildAt by the parent field, in file order");
    }

    void CheckArraysAndStrings(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kChrRaces;
        WriteTable(folder, entry, { { 2 }, { 4 }, { 6 } });
        const WXL_Db2ChrRacesApi* api = Db2Tables(&Service()).Get<WXL_Db2ChrRacesApi>();
        WXL_Db2ChrRacesRow row = Fresh<WXL_Db2ChrRacesRow>();
        Check(api && api->Status() == 1 && api->Count() == 3, "arrays and strings: loaded, 3 rows");
        Check(api->Find(6, &row) == 1 && Same(row.clientPrefix, TextOf(entry, 0, 0, 6)) && Same(row.name, TextOf(entry, 2, 0, 6)) &&
                  Same(row.nameFemale, TextOf(entry, 3, 0, 6)),
              "strings read as the file's text");
        Check(row.flags == 15060 && row.playableRaceBit == 28060 && row.alteredFormStartVisualKitId[0] == 23060 &&
                  row.alteredFormStartVisualKitId[2] == 23062 && row.alteredFormFinishVisualKitId[1] == 24061,
              "values and arrays of values, each element");
        Check(Bits(row.alteredFormCustomizeOffsetFallback[2]) == 30062 && Bits(row.alteredFormCustomizeRotationFallback) == 31060,
              "a float's 32 bits are the file's");
        Check(api->Find(4, &row) == 1 && row.name && !*row.name && row.clientFileString && !*row.clientFileString,
              "a row holding no string reads \"\", never null");
        WXL_Db2ChrRacesRow again = Fresh<WXL_Db2ChrRacesRow>();
        Check(api->Find(2, &row) == 1 && api->Find(2, &again) == 1 && row.name == again.name && Same(row.name, TextOf(entry, 2, 0, 2)),
              "a string stays where it is from one call to the next");
    }

    void CheckTruncation()
    {
        const WXL_Db2ChrRacesApi* api = Db2Tables(&Service()).Get<WXL_Db2ChrRacesApi>();
        WXL_Db2ChrRacesRow row = Fresh<WXL_Db2ChrRacesRow>();
        row.structSize = offsetof(WXL_Db2ChrRacesRow, name);
        Check(api->Find(6, &row) == 1 && row.id == 6 && row.clientPrefix && row.clientFileString &&
                  Untouched(&row.name, sizeof row - offsetof(WXL_Db2ChrRacesRow, name)) && row.structSize == offsetof(WXL_Db2ChrRacesRow, name),
              "a row struct that ends before `name`: the fields before it filled, nothing after, structSize kept");

        row = Fresh<WXL_Db2ChrRacesRow>();
        row.structSize = offsetof(WXL_Db2ChrRacesRow, flags) + sizeof row.flags;
        Check(api->At(0, &row) == 1 && row.flags == 15020 && Untouched(&row.factionId, sizeof row - offsetof(WXL_Db2ChrRacesRow, factionId)),
              "a row struct that ends after `flags`: the strings and the flags filled");

        row = Fresh<WXL_Db2ChrRacesRow>();
        row.structSize = sizeof row.structSize;
        Check(api->At(0, &row) == 1 && row.structSize == sizeof row.structSize && Untouched(&row.id, sizeof row - sizeof row.structSize),
              "a row struct of structSize only: nothing but structSize");

        // A caller built against a later version: a longer struct, the bytes past this version's untouched.
        struct Later
        {
            WXL_Db2ChrRacesRow row;
            uint32_t extra[4];
        } later;
        Wipe(later);
        later.row.structSize = sizeof later;
        Check(api->At(1, &later.row) == 1 && later.row.id == 4 && later.row.structSize == sizeof later &&
                  later.row.neutralRaceId == 40040 && Untouched(later.extra, sizeof later.extra),
              "a longer struct: filled as far as this version goes, the rest untouched, structSize kept");
    }

    void CheckRefused(const fs::path& folder)
    {
        {
            const std::string garbage = "not a table";
            WriteBytes(folder, catalog::kPositioner.definition->filename, std::vector<uint8_t>(garbage.begin(), garbage.end()));
        }
        const WXL_Db2PositionerApi* api = Db2Tables(&Service()).Get<WXL_Db2PositionerApi>();
        WXL_Db2PositionerRow row = Fresh<WXL_Db2PositionerRow>();
        Check(api != nullptr, "Table() gives the function table of a table whose file is refused");
        Check(api->Status() == -1 && api->Count() == 0 && api->At(0, &row) == 0 && api->Find(1, &row) == 0 &&
                  Untouched(&row.id, sizeof row - sizeof row.structSize),
              "a refused file: status -1, no row, the row untouched");
        char error[256] = "";
        Check(Service().Open("Positioner", error, sizeof error) == nullptr && *error, "Open of a refused table: NULL with the reason");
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

    void CheckOpen(const fs::path& folder)
    {
        const WXL_Db2Api& db2 = Service();
        void* lower = db2.Open("animationdata", nullptr, 0);
        void* upper = db2.Open("ANIMATIONDATA", nullptr, 0);
        void* mixed = db2.Open("AnImAtIoNdAtA", nullptr, 0);
        Check(lower && upper && mixed, "Open finds a table by its name in any case");
        Check(db2.RowCount(lower) == 5 && db2.RowCount(mixed) == 5, "its rows");
        const void* row = db2.RowAt(lower, 0);
        Check(row && db2.RowId(row) == 7 && db2.RowAt(lower, 5) == nullptr && db2.RowAt(lower, 4) && db2.RowId(db2.RowAt(lower, 4)) == 9, "RowAt, RowId");
        Check(db2.RowAt(upper, 0) == row, "two handles of a table share its decoded rows");
        Check(db2.FindRow(mixed, 3) && db2.RowId(db2.FindRow(mixed, 3)) == 3 && db2.FindRow(mixed, 2) == nullptr, "FindRow");
        Check(db2.Value(lower, row, "Fallback", 0) == 70 && db2.Value(lower, row, "Flags", 1) == 3071 && db2.Value(lower, row, "Missing", 0) == 0,
              "Value reads through the catalogue's field names");
        Check(db2.FieldIndex(lower, "Flags") == 3 && db2.FieldIndex(lower, "Missing") == kMissingField && db2.ElementCount(lower, "Flags") == 2 &&
                  db2.ElementCount(lower, "Missing") == 0,
              "FieldIndex, ElementCount");
        Check(db2.LayoutHash(lower) == 0 && db2.TableHash(lower) == 0, "LayoutHash, TableHash");
        Check(db2.RowCount(nullptr) == 0 && db2.RowAt(nullptr, 0) == nullptr && db2.RowId(nullptr) == 0 && db2.Value(nullptr, row, "Fallback", 0) == 0,
              "a null handle reads as nothing");
        db2.Release(lower);
        Check(db2.RowCount(upper) == 5, "releasing a handle leaves the others");
        db2.Release(upper);
        db2.Release(mixed);
        db2.Release(nullptr);

        // The relationship block's parent and a relation, by name.
        void* events = db2.Open("spellvisualevent", nullptr, 0);
        const void* event = events ? db2.FindRow(events, 13) : nullptr;
        Check(event && db2.RowParentId(event) == 100 && db2.RelationKey(events, event, "SpellVisualID") == 100 &&
                  db2.RelationKey(events, event, "Missing") == 0,
              "RowParentId, RelationKey");
        db2.Release(events);

        // Strings by name.
        void* races = db2.Open("CHRRACES", nullptr, 0);
        const void* race = races ? db2.FindRow(races, 6) : nullptr;
        Check(race && Same(db2.String(races, race, "Name_lang", 0), TextOf(catalog::kChrRaces, 2, 0, 6)) &&
                  db2.String(races, race, "Missing", 0) == nullptr,
              "String reads through the catalogue's field names");
        db2.Release(races);

        char error[256] = "";
        Check(db2.Open("NoSuchTable", error, sizeof error) == nullptr && std::string(error).find("NoSuchTable") != std::string::npos,
              "Open of an unknown name: NULL, the name in the reason");
        char tiny[8] = "";
        Check(db2.Open("NoSuchTable", tiny, sizeof tiny) == nullptr && std::strlen(tiny) == sizeof tiny - 1, "a short error buffer is cut and ended");
        Check(db2.Open(nullptr, error, sizeof error) == nullptr && db2.Open("Animation", nullptr, 0) == nullptr, "no name, a name that is a prefix: NULL");

        // Prefetch by name: the file is read now, the next Open takes the decoded table.
        WriteTable(folder, catalog::kSpellVisualAnim, { { 1 }, { 2 }, { 3 } });
        Check(db2.Prefetch("spellvisualANIM") == 1 && db2.Prefetch("SpellVisualAnim") == 1 && db2.Prefetch("NoSuchTable") == 0 && db2.Prefetch(nullptr) == 0,
              "Prefetch by name: started, asked again, an unknown name refused");
        void* anim = db2.Open("SpellVisualAnim", nullptr, 0);
        Check(anim && db2.RowCount(anim) == 3, "Open takes the table Prefetch decoded");
        db2.Release(anim);
        WriteTable(folder, catalog::kPositionerState, { { 8 }, { 9 } });
        const WXL_Db2PositionerStateApi* state = Db2Tables(&db2).Get<WXL_Db2PositionerStateApi>();
        state->Prefetch();
        Check(state->Count() == 2 && state->Status() == 1, "a table's own Prefetch, then its first call");
    }

    void CheckSparse(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kSpellItemEnchantment;
        std::vector<test::sparsew::Field> fields;
        for (const Field& field : entry.definition->fields) fields.push_back({ 4, field.elements, field.string });
        test::sparsew::Section section;
        for (uint32_t id : { 21u, 22u, 24u })
        {
            test::sparsew::Row row;
            row.id = id;
            for (size_t field = 0; field < entry.definition->fields.size(); ++field)
                for (size_t element = 0; element < std::max<uint16_t>(1, entry.definition->fields[field].elements); ++element)
                    if (entry.definition->fields[field].string) row.texts.push_back(TextOf(entry, field, element, id));
                    else row.values.push_back(ValueOf(entry, field, element, { id, 0 }));
            section.rows.push_back(row);
        }
        WriteBytes(folder, entry.definition->filename, test::sparsew::Write(entry.definition->layoutHash, fields, { section }));

        // The strings of a sparse table are the catalogue's to name: the consumer declares nothing.
        const WXL_Db2SpellItemEnchantmentApi* api = Db2Tables(&Service()).Get<WXL_Db2SpellItemEnchantmentApi>();
        WXL_Db2SpellItemEnchantmentRow row = Fresh<WXL_Db2SpellItemEnchantmentRow>();
        Check(api && api->Status() == 1 && api->Count() == 3, "a sparse table: loaded, 3 rows");
        Check(api->Find(22, &row) == 1 && Same(row.name, TextOf(entry, 0, 0, 22)) && row.itemVisual == 22220,
              "its inline string and its value read");
        Check(api->Find(24, &row) == 1 && row.name && !*row.name, "an empty inline string reads \"\"");
        void* table = Service().Open("SpellItemEnchantment", nullptr, 0);
        const void* found = table ? Service().FindRow(table, 21) : nullptr;
        Check(found && Same(Service().String(table, found, "Name_lang", 0), TextOf(entry, 0, 0, 21)) &&
                  Same(Service().String(table, found, "HordeName_lang", 0), TextOf(entry, 1, 0, 21)) &&
                  Service().String(table, found, "Duration", 0) == nullptr,
              "Open reads a sparse table's strings by name, and not a field the catalogue does not declare a string");
        Service().Release(table);
    }
}

int main()
{
    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-tableapi-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder / "DBFilesClient");
    const fs::path before = fs::current_path();
    fs::current_path(folder);

    CheckTable();
    CheckPlain(folder);
    CheckRelationshipParent(folder);
    CheckFieldParent(folder);
    CheckArraysAndStrings(folder);
    CheckTruncation();
    CheckRefused(folder);
    CheckLookups(folder);
    CheckSparse(folder);
    CheckOpen(folder);

    fs::current_path(before);
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return test::Result();
}
