// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.db2 entry point on made-up WDC5 files of real catalogue tables, written as loose DBFilesClient\ files under a
// temporary folder (the working directory the loose files are read from; the client's locale is off, as in every test):
// Table() hands out each table's typed API (a plain table, a parent from the relationship block, a parent field, arrays
// and strings, a sparse table), whose calls fill at most structSize bytes; Open() reads a table by its catalogue name in
// any case. A table of the test's own, outside the catalogue, covers the FindBy and FindAllBy entries on rows it controls.
// This file holds the service's own table and runs every check in order; the others are in TableApiTyped.cpp,
// TableApiLookups.cpp and TableApiOpen.cpp, with what they share in TableApiHelpers.hpp.

#include "TableApiHelpers.hpp"

#include <wxl/Db2.hpp>
#include <wxl/db2/AnimationData.h>

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

namespace
{
    using namespace table_api_test;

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

        using Animation = wxl::Db2TableTraits<WXL_Db2AnimationDataApi>;
        Check(db2.Table(0, 1) == nullptr && db2.Table(60000, 1) == nullptr, "Table() refuses an unknown id");
        Check(db2.Table(Animation::kId, Animation::kVersion + 1) == nullptr, "Table() refuses a version above the table's");
        Check(db2.Table(Animation::kId, Animation::kVersion) != nullptr, "Table() gives the table at its own version");

        const wxl::Db2 tables(&db2);
        Check(tables && tables.Get<WXL_Db2AnimationDataApi>() == db2.Table(Animation::kId, Animation::kVersion),
              "Db2::Get gives the table of its API type");
        Check(!wxl::Db2() && wxl::Db2().Get<WXL_Db2AnimationDataApi>() == nullptr, "an absent service gives no table");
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
