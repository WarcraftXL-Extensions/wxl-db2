// SPDX-License-Identifier: GPL-3.0-or-later
// The catalogue (src/catalog): its definitions validate as one set, its ids are unique and found, and its shared tables
// are shared: two holders of an entry see one instance, a table nobody holds is decoded again by the next Hold, a refusal
// is kept, a prefetched table is the one Hold takes. The tables under test are made-up WDC5 files of entries outside the
// catalogue (ids of their own), written as loose DBFilesClient\ files under a temporary folder, which is the working
// directory the loose files are read from; the client's locale is off, as in every test.

#include "catalog/Catalog.hpp"
#include "catalog/gen/Catalog.gen.hpp"

#include "Check.hpp"
#include "Wdc5Writer.hpp"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    constexpr Field kFields[] = { { "ID" }, { "Value" }, { "Pair", 2 } };
    constexpr Definition kShared{ "catalogshared", "catalogshared.db2", 0, kFields };
    constexpr Definition kAhead{ "catalogahead", "catalogahead.db2", 0, kFields };
    constexpr Definition kRefused{ "catalogrefused", "catalogrefused.db2", 0, kFields };

    // Entries outside the catalogue: ids no table of kTables takes.
    constexpr catalog::Entry kSharedEntry{ 60001, "CatalogShared", 1, &kShared, 0, {} };
    constexpr catalog::Entry kAheadEntry{ 60002, "CatalogAhead", 1, &kAhead, 0, {} };
    constexpr catalog::Entry kRefusedEntry{ 60003, "CatalogRefused", 1, &kRefused, 0, {} };

    std::atomic<int> g_loads{ 0 };

    /// Table::Load calls this once per table it reads, the refused ones too; a prefetched table is decoded from bytes and not counted.
    void CountLoad(const LoadTime&) { ++g_loads; }

    void WriteFile(const fs::path& path, uint32_t rows)
    {
        test::wdc5w::Section section;
        for (uint32_t id = 1; id <= rows; ++id) section.rows.push_back({ id, { id, id * 3, id + 7, id ^ 0x55 } });
        const std::vector<uint8_t> file = test::wdc5w::Write(0, { 1, 1, 2 }, { 32, 32, 16 }, { section });
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size()));
    }

    void CheckDefinitions()
    {
        std::string error;
        Check(catalog::ValidateCatalog(&error), ("every definition of the catalogue validates as one set: " + error).c_str());

        std::vector<Definition> definitions;
        for (const catalog::Entry* entry : catalog::kTables) definitions.push_back(*entry->definition);
        Check(ValidateDefinitions(definitions, &error), ("ValidateDefinitions over every definition: " + error).c_str());

        // A subset names tables it does not hold: the reason the catalogue validates whole.
        const Definition lone[] = { catalog::kChrRaceXChrModelDefinition };
        Check(!ValidateDefinitions(lone, &error), "a definition validated without the tables its relations name is refused");

        std::set<uint32_t> ids;
        std::set<std::string_view> names;
        bool found = true, complete = true;
        for (const catalog::Entry* entry : catalog::kTables)
        {
            ids.insert(entry->id);
            names.insert(entry->name);
            found = found && catalog::FindTable(entry->id) == entry;
            complete = complete && entry->definition && !entry->definition->fields.empty() && entry->id != 0;
            for (const catalog::Column& column : entry->columns)
                complete = complete && column.field < entry->definition->fields.size() && column.offset < entry->rowSize;
        }
        Check(ids.size() == std::size(catalog::kTables), "the catalogue's ids are unique");
        Check(names.size() == std::size(catalog::kTables), "the catalogue's names are unique");
        Check(found, "FindTable finds each entry by its id");
        Check(complete, "every entry has a definition, an id and columns inside its fields and its row");
        Check(catalog::FindTable(0) == nullptr && catalog::FindTable(60001) == nullptr, "FindTable finds no table of an unknown id");
        bool ascending = true;
        for (size_t i = 1; i < std::size(catalog::kTables); ++i)
            ascending = ascending && catalog::kTables[i - 1]->id < catalog::kTables[i]->id;
        Check(ascending, "kTables is by ascending id");
    }

    void CheckSharing(const fs::path& folder)
    {
        WriteFile(folder / "DBFilesClient" / "catalogshared.db2", 40);
        const int before = g_loads;

        catalog::Held first = catalog::Hold(kSharedEntry);
        catalog::Held second = catalog::Hold(kSharedEntry);
        Check(first && second, "a table of the made-up file is held");
        Check(first.Get() == second.Get() && g_loads == before + 1, "two holders of an entry share one instance, decoded once");
        Check(first->Rows().size() == 40 && first->Find(40) && first->Value(*first->Find(7), "Value") == 21, "the held table holds the file's rows");

        // Concurrent holders, while a handle is held and after it is gone.
        std::vector<const Table*> seen(8, nullptr);
        {
            std::vector<std::thread> threads;
            for (size_t i = 0; i < seen.size(); ++i)
                threads.emplace_back([&seen, i] { seen[i] = catalog::Hold(kSharedEntry).Get(); });
            for (std::thread& thread : threads) thread.join();
        }
        bool same = true;
        for (const Table* table : seen) same = same && table == first.Get();
        Check(same && g_loads == before + 1, "holders on other threads get the same instance");

        first.Reset();
        second.Reset();
        // Nobody holds it: the file is read again, and what it holds now is what the next Hold sees.
        WriteFile(folder / "DBFilesClient" / "catalogshared.db2", 5);
        catalog::Held again = catalog::Hold(kSharedEntry);
        Check(again && again->Rows().size() == 5 && g_loads == before + 2, "a Hold after every handle is gone decodes the table again");
        again.Reset();

        // Threads asking at once while nobody holds it: one decoding, one instance. Each keeps its handle until every
        // thread has asked.
        std::vector<const Table*> racing(8, nullptr);
        std::atomic<size_t> asked{ 0 };
        {
            std::vector<std::thread> threads;
            for (size_t i = 0; i < racing.size(); ++i)
                threads.emplace_back([&racing, &asked, i] {
                    const catalog::Held held = catalog::Hold(kSharedEntry);
                    racing[i] = held.Get();
                    ++asked;
                    while (asked < racing.size()) std::this_thread::yield();
                });
            for (std::thread& thread : threads) thread.join();
        }
        bool one = racing[0] != nullptr;
        for (const Table* table : racing) one = one && table == racing[0];
        Check(one && g_loads == before + 3, "threads asking at once while nobody holds the table share one decoding");
    }

    void CheckEmptyHandle()
    {
        const catalog::Held none;
        Check(!none && none.Get() == nullptr && none->Rows().empty() && none->Find(1) == nullptr,
              "an empty handle reads as a table of no row");
        Check(none->FieldIndex("Value") == kMissingField && none->Value(wdc5::Row{ 1, 0, 0 }, "Value") == 0,
              "an empty handle reads as a table of no field");
    }

    void CheckPrefetch(const fs::path& folder)
    {
        WriteFile(folder / "DBFilesClient" / "catalogahead.db2", 120);
        const int before = g_loads;
        Check(catalog::Prefetch(kAheadEntry) && catalog::Prefetch(kAheadEntry), "Prefetch reads the file and accepts a second ask");
        const catalog::Held held = catalog::Hold(kAheadEntry);
        Check(held && held->Rows().size() == 120, "Hold takes the table the worker decoded");
        Check(g_loads == before, "the prefetched table is not read again");
        Check(catalog::Prefetch(kAheadEntry), "Prefetch of a held table is accepted");
        Check(catalog::Hold(kAheadEntry).Get() == held.Get(), "the table prefetched is the one every later Hold shares");
    }

    void CheckRefusal(const fs::path& folder)
    {
        const int before = g_loads;
        std::string error;
        // A file that is there but not a WDC5 table: a missing loose file would fall back to the client's archives,
        // which a test process does not have.
        {
            std::ofstream out(folder / "DBFilesClient" / "catalogrefused.db2", std::ios::binary);
            out << "not a table";
        }
        const catalog::Held none = catalog::Hold(kRefusedEntry, &error);
        Check(!none && !error.empty(), ("a table whose file does not decode is refused with a reason: " + error).c_str());

        // The file is replaced by a valid one: the refusal is kept, the table is not read again at each call.
        WriteFile(folder / "DBFilesClient" / "catalogrefused.db2", 3);
        std::string again;
        const catalog::Held still = catalog::Hold(kRefusedEntry, &again);
        Check(!still && again == error && g_loads == before + 1, "a refusal is kept: no second read");
        Check(!catalog::Prefetch(kRefusedEntry) && g_loads == before + 1, "Prefetch of a refused table is refused");
    }
}

int main()
{
    CheckDefinitions();
    CheckEmptyHandle();

    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-catalog-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder / "DBFilesClient");
    const fs::path before = fs::current_path();
    fs::current_path(folder);
    SetLoadTimeLog(&CountLoad);

    CheckSharing(folder);
    CheckPrefetch(folder);
    CheckRefusal(folder);

    SetLoadTimeLog(nullptr);
    fs::current_path(before);
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return test::Result();
}
