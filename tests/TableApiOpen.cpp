// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.db2 calls by name: Open() finds a table by its catalogue name in any case, its handles read rows, values,
// relations and strings through the catalogue's field names; Prefetch() by name, and a table's own Prefetch.

#include "TableApiHelpers.hpp"

#include <wxl/Db2.hpp>
#include <wxl/db2/PositionerState.h>

#include <cstring>
#include <string>

namespace table_api_test
{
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
        const WXL_Db2PositionerStateApi* state = wxl::Db2(&db2).Get<WXL_Db2PositionerStateApi>();
        state->Prefetch();
        Check(state->Count() == 2 && state->Status() == 1, "a table's own Prefetch, then its first call");
    }
}
