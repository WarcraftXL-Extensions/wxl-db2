// SPDX-License-Identifier: GPL-3.0-or-later
// The pieces of the catalogue's Prefetch (wxl.db2's Prefetch by name, and each table API's): a table file read by ReadTableBytes on the calling thread, then decoded by
// Table::LoadBytes on a thread of its own, reads back as Table::Load reads the same file (rows, ids, values, strings, copies).
// The file is a made-up WDC5 written as a loose DBFilesClient\ file under a temporary folder (the folder the loose files are read
// from is the working directory); the client's locale is off, as in every test: the plain file.

#include "table/Db2Table.hpp"

#include "Check.hpp"
#include "Wdc5Writer.hpp"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    constexpr Field      kFields[] = { { "ID" }, { "Value" }, { "Pair", 2 } };
    constexpr Definition kDefinition{ "prefetch", "prefetch.db2", 0, kFields };

    std::vector<uint8_t> BuildFile()
    {
        test::wdc5w::Section first, second;
        for (uint32_t id = 1; id <= 500; ++id) first.rows.push_back({ id, { id, id * 3, id + 7, id ^ 0x55 } });
        for (uint32_t id = 900; id < 1200; ++id) second.rows.push_back({ id, { id, id / 2, 1, 2 } });
        second.copies.push_back({ 5000, 12 });
        return test::wdc5w::Write(0, { 1, 1, 2 }, { 32, 32, 16 }, { first, second });
    }
}

int main()
{
    const fs::path folder = fs::temp_directory_path() / ("wxl-db2-prefetch-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder / "DBFilesClient");
    {
        const std::vector<uint8_t> file = BuildFile();
        std::ofstream out(folder / "DBFilesClient" / "prefetch.db2", std::ios::binary);
        out.write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size()));
    }
    const fs::path before = fs::current_path();
    fs::current_path(folder);

    Table loaded;
    std::string error;
    Check(loaded.Load(kDefinition, &error), ("the made-up file loads as a table " + error).c_str());

    std::vector<uint8_t> bytes;
    std::string path, why;
    bool localized = true;
    Check(ReadTableBytes(kDefinition.filename, bytes, path, localized, why) && !bytes.empty(), "ReadTableBytes reads the loose file");
    Check(!localized && path == "DBFilesClient\\prefetch.db2", ("the plain file, under DBFilesClient\\ (the locale is off): " + path).c_str());

    // the decoding on a thread of its own, as Prefetch runs it
    auto decoded = std::async(std::launch::async, [&bytes]() {
        auto table = std::make_unique<Table>();
        std::string e;
        if (!table->LoadBytes(kDefinition, bytes.data(), bytes.size(), &e)) table.reset();
        return table;
    });
    const std::unique_ptr<Table> threaded = decoded.get();
    Check(threaded != nullptr, "the bytes decode on another thread");
    if (threaded)
    {
        bool same = threaded->Rows().size() == loaded.Rows().size() && threaded->Rows().size() == 801;
        for (size_t i = 0; same && i < loaded.Rows().size(); ++i)
        {
            const wdc5::Row& a = loaded.Rows()[i];
            const wdc5::Row& b = threaded->Rows()[i];
            same = a.id == b.id && a.parentId == b.parentId && loaded.Value(a, "Value") == threaded->Value(b, "Value") &&
                   loaded.Value(a, "Pair", 0) == threaded->Value(b, "Pair", 0) && loaded.Value(a, "Pair", 1) == threaded->Value(b, "Pair", 1);
        }
        const wdc5::Row* copy = threaded->Find(5000);
        same = same && copy && threaded->Value(*copy, "Value") == 36;
        Check(same, "the table decoded on another thread reads as Table::Load's: 801 rows, the same ids, values and copy");
    }

    fs::current_path(before);
    std::error_code ignored;
    fs::remove_all(folder, ignored);
    return test::Result();
}
