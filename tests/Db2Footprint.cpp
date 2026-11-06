// SPDX-License-Identifier: GPL-3.0-or-later
// Loads real DB2 files twice, as they were stored before (ReferenceTable: a vector per row, a hash of ids) and flat
// (wdc5::Table), counts the heap each one holds, and checks every row reads back identical. Prints a table.
//
//   wxl-db2-footprint [folder|file.db2]...
//
// With no argument it reads the folder $WXL_DB2_CLIENT_DBFILES (a client's DBFilesClient\) and the 12.1.7
// TextureFileData, ModelFileData and CreatureDisplayInfo found in the folder $WXL_DB2_REFERENCE_12_1_7. Skips (77)
// when none of them is there. A parity mismatch is a failure (1).

#include "ReferenceTable.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#include <vector>

namespace
{
    // Every allocation the program makes is counted, so a table's cost is what its load leaves allocated.
    size_t g_liveBytes = 0;
    size_t g_liveAllocations = 0;
    constexpr size_t kHeader = 16;
}

void* operator new(size_t size)
{
    void* raw = std::malloc(size + kHeader);
    if (!raw) throw std::bad_alloc();
    *static_cast<size_t*>(raw) = size;
    g_liveBytes += size;
    ++g_liveAllocations;
    return static_cast<char*>(raw) + kHeader;
}

void operator delete(void* pointer) noexcept
{
    if (!pointer) return;
    char* raw = static_cast<char*>(pointer) - kHeader;
    g_liveBytes -= *reinterpret_cast<size_t*>(raw);
    --g_liveAllocations;
    std::free(raw);
}

void operator delete(void* pointer, size_t) noexcept { operator delete(pointer); }
void* operator new[](size_t size) { return operator new(size); }
void operator delete[](void* pointer) noexcept { operator delete(pointer); }
void operator delete[](void* pointer, size_t) noexcept { operator delete(pointer); }

namespace
{
    namespace fs = std::filesystem;
    using namespace wxl_db2;

    constexpr size_t kAllocatorOverhead = 16; // per heap block, the report's figure

    struct Cost
    {
        size_t bytes = 0;
        size_t blocks = 0;
        size_t Heap() const { return bytes + blocks * kAllocatorOverhead; }
    };

    struct Mark
    {
        size_t bytes = g_liveBytes, blocks = g_liveAllocations;
        Cost Since() const { return {g_liveBytes - bytes, g_liveAllocations - blocks}; }
    };

    bool Parity(const wdc5::Table& flat, const test::ReferenceTable& old, size_t fields)
    {
        if (flat.Rows().size() != old.rows.size()) return false;
        for (size_t i = 0; i < old.rows.size(); ++i)
        {
            const wdc5::Row& row = flat.Rows()[i];
            const test::ReferenceRow& was = old.rows[i];
            if (row.id != was.id) return false;
            for (size_t f = 0; f < fields; ++f)
            {
                const size_t n = old.fieldOffsets[f + 1] - old.fieldOffsets[f];
                if (flat.ElementCount(f) != n) return false;
                for (size_t e = 0; e < n; ++e)
                {
                    if (flat.Value(row, f, e) != was.values[old.fieldOffsets[f] + e]) return false;
                    const char* a = flat.String(row, f, e);
                    const char* b = old.String(was, f, e);
                    if ((a == nullptr) != (b == nullptr) || (a && std::strcmp(a, b) != 0)) return false;
                }
            }
        }
        for (const auto& [id, at] : old.byId)
        {
            const wdc5::Row* row = flat.Find(id);
            if (!row || row->id != id || row->record != old.rows[at].record) return false;
        }
        // Ids that are not rows stay absent: probe each neighbour.
        for (const auto& [id, at] : old.byId)
            for (uint32_t probe : {id + 1, id - 1})
                if ((flat.Find(probe) != nullptr) != (old.byId.count(probe) != 0)) return false;
        return true;
    }

    std::vector<uint8_t> ReadFile(const fs::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    struct Totals
    {
        Cost before, after;
        size_t fileBytes = 0;
        int tables = 0, failures = 0;
    };

    void Run(const fs::path& path, Totals& totals)
    {
        const std::vector<uint8_t> bytes = ReadFile(path);
        const std::string name = path.filename().string();
        std::vector<wdc5::FieldShape> shapes;
        std::string error;
        if (!wdc5::Table::DiscoverShapes(bytes.data(), bytes.size(), shapes, &error))
        {
            std::printf("%-38s skipped: %s\n", name.c_str(), error.c_str());
            return;
        }

        Cost before, after;
        test::ReferenceTable* old = new test::ReferenceTable;
        {
            const Mark mark;
            if (!old->Load(bytes.data(), bytes.size(), shapes))
            {
                std::printf("%-38s skipped: not readable by this layer (sparse or encrypted)\n", name.c_str());
                delete old;
                return;
            }
            before = mark.Since();
        }
        wdc5::Table* flat = new wdc5::Table;
        {
            const Mark mark;
            if (!flat->Load(bytes.data(), bytes.size(), shapes, 0, &error))
            {
                std::printf("%-38s FAIL flat load: %s\n", name.c_str(), error.c_str());
                ++totals.failures;
                delete flat;
                delete old;
                return;
            }
            after = mark.Since();
        }
        const bool same = Parity(*flat, *old, shapes.size());
        const wdc5::Footprint f = flat->Measure();
        std::printf("%-38s %9zu rows %5zu fields stride %3u  %s | before %9.1f KiB (%7zu blocks)  after %9.1f KiB (%zu blocks)"
                    "  heap est. %9.1f -> %9.1f KiB  %5.1f%%  %s\n",
                    name.c_str(), f.rows, shapes.size(), f.stride, f.denseIndex ? "dense " : "sorted",
                    before.bytes / 1024.0, before.blocks, after.bytes / 1024.0, after.blocks, before.Heap() / 1024.0,
                    after.Heap() / 1024.0, before.Heap() ? 100.0 * after.Heap() / before.Heap() : 0.0, same ? "parity ok" : "PARITY FAIL");
        totals.before.bytes += before.bytes, totals.before.blocks += before.blocks;
        totals.after.bytes += after.bytes, totals.after.blocks += after.blocks;
        totals.fileBytes += bytes.size();
        ++totals.tables;
        totals.failures += same ? 0 : 1;
        delete flat;
        delete old;
    }

    void Collect(const fs::path& path, std::vector<fs::path>& out)
    {
        std::error_code ec;
        if (fs::is_directory(path, ec))
        {
            std::vector<fs::path> found;
            for (const auto& entry : fs::directory_iterator(path, ec))
                if (entry.is_regular_file() && entry.path().extension() == ".db2") found.push_back(entry.path());
            std::sort(found.begin(), found.end());
            out.insert(out.end(), found.begin(), found.end());
        }
        else if (fs::is_regular_file(path, ec)) out.push_back(path);
    }

    std::string EnvOr(const char* name, const char* fallback)
    {
        const char* value = std::getenv(name);
        return value && *value ? value : fallback;
    }
}

int main(int argc, char** argv)
{
    std::vector<fs::path> files;
    for (int i = 1; i < argc; ++i) Collect(argv[i], files);
    if (argc == 1)
    {
        Collect(EnvOr("WXL_DB2_CLIENT_DBFILES", ""), files);
        const fs::path reference = EnvOr("WXL_DB2_REFERENCE_12_1_7", "");
        if (!reference.empty())
            for (const char* name : {"texturefiledata.db2", "modelfiledata.db2", "creaturedisplayinfo.db2"})
                Collect(reference / name, files);
    }
    if (files.empty())
    {
        std::printf("no DB2 files found: skipped\n");
        return 77;
    }

    Totals totals;
    for (const fs::path& file : files) Run(file, totals);
    std::printf("\n%d tables, files %.1f KiB, heap before %.1f KiB (%zu blocks), after %.1f KiB (%zu blocks); "
                "heap estimate (+%zu bytes a block) %.1f -> %.1f KiB\n",
                totals.tables, totals.fileBytes / 1024.0, totals.before.bytes / 1024.0, totals.before.blocks,
                totals.after.bytes / 1024.0, totals.after.blocks, kAllocatorOverhead, totals.before.Heap() / 1024.0,
                totals.after.Heap() / 1024.0);
    if (totals.failures) std::printf("%d FAILURES\n", totals.failures);
    return totals.failures ? 1 : 0;
}
