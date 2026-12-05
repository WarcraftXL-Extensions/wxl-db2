// SPDX-License-Identifier: GPL-3.0-or-later
// Each catalogue table's typed API from Table(), on made-up files: a plain table, a parent from the relationship block,
// a parent field, arrays and strings, calls that fill at most structSize bytes, a refused file, a sparse table.

#include "TableApiHelpers.hpp"
#include "Wdc5SparseWriter.hpp"

#include <wxl/Db2.hpp>
#include <wxl/db2/AnimKitSegment.h>
#include <wxl/db2/AnimationData.h>
#include <wxl/db2/ChrRaces.h>
#include <wxl/db2/Positioner.h>
#include <wxl/db2/SpellItemEnchantment.h>
#include <wxl/db2/SpellVisualEvent.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace table_api_test
{
    namespace
    {
        uint32_t Bits(float value)
        {
            uint32_t bits = 0;
            std::memcpy(&bits, &value, sizeof bits);
            return bits;
        }
    }

    void CheckPlain(const fs::path& folder)
    {
        const catalog::Entry& entry = catalog::kAnimationData;
        WriteTable(folder, entry, { { 7 }, { 3 }, { 5 }, { 1 }, { 9 } });
        const WXL_Db2AnimationDataApi* api = wxl::Db2(&Service()).Get<WXL_Db2AnimationDataApi>();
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
        const WXL_Db2SpellVisualEventApi* api = wxl::Db2(&Service()).Get<WXL_Db2SpellVisualEventApi>();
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
        const WXL_Db2AnimKitSegmentApi* api = wxl::Db2(&Service()).Get<WXL_Db2AnimKitSegmentApi>();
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
        const WXL_Db2ChrRacesApi* api = wxl::Db2(&Service()).Get<WXL_Db2ChrRacesApi>();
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
        const WXL_Db2ChrRacesApi* api = wxl::Db2(&Service()).Get<WXL_Db2ChrRacesApi>();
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
        const WXL_Db2PositionerApi* api = wxl::Db2(&Service()).Get<WXL_Db2PositionerApi>();
        WXL_Db2PositionerRow row = Fresh<WXL_Db2PositionerRow>();
        Check(api != nullptr, "Table() gives the function table of a table whose file is refused");
        Check(api->Status() == -1 && api->Count() == 0 && api->At(0, &row) == 0 && api->Find(1, &row) == 0 &&
                  Untouched(&row.id, sizeof row - sizeof row.structSize),
              "a refused file: status -1, no row, the row untouched");
        char error[256] = "";
        Check(Service().Open("Positioner", error, sizeof error) == nullptr && *error, "Open of a refused table: NULL with the reason");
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
        const WXL_Db2SpellItemEnchantmentApi* api = wxl::Db2(&Service()).Get<WXL_Db2SpellItemEnchantmentApi>();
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
