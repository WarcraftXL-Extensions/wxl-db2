// SPDX-License-Identifier: GPL-3.0-or-later
// The FileDataID -> path tables on files DB2Gen's writer made (argv[1]: their folder), merged across tables, refused
// when malformed, and on a real export (argv[2], or $WXL_FDID_EXPORT_DIR: its DBFilesClient folder; skipped absent).

#include "Check.hpp"
#include "names/DiskFiles.hpp"
#include "names/FdidTables.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2::names;
    using test::Check;

    bool Is(const char* name, const char* expected) { return name && std::strcmp(name, expected) == 0; }

    std::vector<uint8_t> Read(const std::string& path)
    {
        std::vector<uint8_t> bytes;
        ReadDiskFile(path.c_str(), bytes);
        return bytes;
    }

    TableAdded Add(FdidTables& tables, const char* source, std::vector<uint8_t> bytes, TableInfo& info)
    {
        return tables.Add(source, std::move(bytes), info);
    }

    bool Refused(const char* what, std::vector<uint8_t> bytes)
    {
        wxl::mem::Account account("test.fdid.tables.refused");
        FdidTables tables(account);
        TableInfo info;
        const bool refused = Add(tables, "x", std::move(bytes), info) == TableAdded::Refused && !info.reason.empty() &&
                             tables.Tables() == 0 && account.Read().liveBytes == 0;
        std::printf("     %s: %s\n", what, info.reason.c_str());
        return refused;
    }

    void Merge(const std::string& dir)
    {
        wxl::mem::Account account("test.fdid.tables");
        FdidTables tables(account);
        TableInfo a, b;
        Check(Add(tables, "DBFilesClient\\TextureFilePath.db2", Read(dir + "\\texture_a.db2"), a) == TableAdded::Added && a.rows == 4,
              "a DB2Gen table read: 4 rows");
        Check(Is(tables.Name(100), "world\\a\\one.blp") && Is(tables.Name(105), "world\\a\\two.blp") &&
                  Is(tables.Name(7), "textures\\seven.blp") && Is(tables.Name(8), "textures\\seven.blp") && !tables.Name(9) &&
                  !tables.Name(0) && !tables.Name(4294967295u),
              "names by id (rows written unsorted: the writer sorts them), unknown ids null");
        Check(Add(tables, "dbfilesclient\\texturefilepath.db2", Read(dir + "\\texture_a.db2"), b) == TableAdded::Known &&
                  tables.Tables() == 1,
              "the same source again (any case): kept once");
        Check(Add(tables, "World\\Maps\\M\\DBFilesClient\\ModelFilePath.db2", Read(dir + "\\model_b.db2"), b) == TableAdded::Added &&
                  b.rows == 3 && b.replaced == 1,
              "a second table: 3 rows, one id named otherwise by the first");
        Check(Is(tables.Name(105), "world\\b\\two_new.blp") && Is(tables.Name(100), "world\\a\\one.blp") &&
                  Is(tables.Name(300), "world\\b\\Three.M2") && Is(tables.Name(301), "world\\b\\Hall.wmo"),
              "merged: the later table wins on a conflict, the others still answer, '/' given as '\\'");
        Check(tables.Tables() == 2 && tables.Rows() == 7 && tables.Bytes() == a.keptBytes + b.keptBytes &&
                  account.Read().liveBytes == tables.Bytes(),
              "memory: the bytes as read, nothing else (accounted)");
        uint32_t seen = 0;
        bool latestFirst = true;
        tables.ForEachName([&](uint32_t id, const char*) { latestFirst &= seen++ != 0 || id == 105 || id == 300 || id == 301; });
        Check(seen == 7 && latestFirst, "ForEachName: every row, the latest table first");

        TableInfo e;
        Check(Add(tables, "empty", Read(dir + "\\empty.db2"), e) == TableAdded::Added && e.rows == 0 && !tables.Name(1),
              "an empty table is accepted and names nothing");
        tables.Clear();
        Check(account.Read().liveBytes == 0 && tables.Tables() == 0 && !tables.Name(100), "cleared: the bytes given back");
    }

    void Unsorted(const std::string& dir)
    {
        // Swaps the first two records (84-byte header, two 4-byte field structures, then 8-byte records).
        std::vector<uint8_t> bytes = Read(dir + "\\texture_a.db2");
        uint8_t* records = bytes.data() + 84 + 8;
        uint8_t first[8];
        std::memcpy(first, records, 8);
        std::memcpy(records, records + 8, 8);
        std::memcpy(records + 8, first, 8);
        const size_t size = bytes.size();
        wxl::mem::Account account("test.fdid.tables.unsorted");
        FdidTables tables(account);
        TableInfo info;
        Check(Add(tables, "unsorted", std::move(bytes), info) == TableAdded::Added && info.keptBytes == size + 4 * 4,
              "an unsorted table is accepted (one index of positions added)");
        Check(Is(tables.Name(100), "world\\a\\one.blp") && Is(tables.Name(105), "world\\a\\two.blp") && Is(tables.Name(8), "textures\\seven.blp"),
              "and still answers by id");
    }

    void Malformed(const std::string& dir)
    {
        const std::vector<uint8_t> good = Read(dir + "\\texture_a.db2");
        auto set32 = [](std::vector<uint8_t>& b, size_t at, uint32_t v) { std::memcpy(b.data() + at, &v, 4); };
        Check(Refused("empty file", {}), "a missing/empty file is refused");
        Check(Refused("truncated header", std::vector<uint8_t>(good.begin(), good.begin() + 40)), "a truncated header is refused");
        auto bad = good;
        bad[0] = 'X';
        Check(Refused("bad magic", bad), "a wrong magic is refused");
        bad = good;
        set32(bad, 12, 12);
        Check(Refused("record size 12", bad), "a record size that is not {id, offset} is refused");
        bad = good;
        Check(Refused("cut in the records", std::vector<uint8_t>(good.begin(), good.begin() + 100)), "records past the file are refused");
        bad = good;
        set32(bad, 4, 1000);
        Check(Refused("rows past the file", bad), "a record count past the file is refused");
        bad = good;
        set32(bad, 84 + 8 + 4, 100000);
        Check(Refused("path offset past the strings", bad), "a path offset past the string block is refused");
        bad = good;
        const uint32_t stringsSize = *reinterpret_cast<const uint32_t*>(good.data() + 16);
        bad[84 + 8 + 4 * 8 + stringsSize - 1] = 'x';
        Check(Refused("unterminated string block", bad), "a string block without its final NUL is refused");
        bad = good;
        set32(bad, 64, 16);
        Check(Refused("id list", bad), "a table with a separate id list is refused");
    }

    void Export(const std::string& dir)
    {
        const std::string texture = dir + "\\TextureFilePath.db2", model = dir + "\\ModelFilePath.db2";
        const std::vector<uint8_t> t = Read(texture), m = Read(model);
        if (t.empty() || m.empty())
        {
            std::printf("skip real export: %s has no TextureFilePath.db2 and ModelFilePath.db2\n", dir.c_str());
            return;
        }
        wxl::mem::Account account("test.fdid.tables.export");
        FdidTables tables(account);
        TableInfo ti, mi;
        Check(Add(tables, "t", t, ti) == TableAdded::Added && Add(tables, "m", m, mi) == TableAdded::Added,
              "the real export: both tables read");
        std::printf("     texture %u rows %llu bytes, model %u rows %llu bytes\n", ti.rows, static_cast<unsigned long long>(ti.keptBytes),
                    mi.rows, static_cast<unsigned long long>(mi.keptBytes));
        uint32_t empty = 0, slash = 0, wrongExtension = 0, rows = 0;
        tables.ForEachName([&](uint32_t id, const char* path) {
            ++rows;
            const char* dot = std::strrchr(path, '.');
            empty += (!*path || id == 0);
            slash += std::strchr(path, '/') != nullptr;
            wrongExtension += !dot;
            if (rows % 997 == 1)
                Check(Is(tables.Name(id), path) || tables.Name(id), "a sampled id of the export resolves");
        });
        Check(rows == ti.rows + mi.rows && ti.rows + mi.rows > 0 && empty == 0 && wrongExtension == 0,
              "every export row has an id and a path with an extension");
        Check(slash == 0, "no '/' left in the kept paths");
    }
}

int main(int argc, char** argv)
{
    const char* fixtures = argc > 1 ? argv[1] : std::getenv("WXL_FDID_FIXTURES");
    if (!fixtures || !*fixtures)
    {
        std::printf("skipped: no fixture folder (luajit or the DB2Gen folder missing)\n");
        return 77;
    }
    const std::string dir = fixtures;
    if (Read(dir + "\\texture_a.db2").empty())
    {
        std::printf("skipped: no fixtures in %s\n", dir.c_str());
        return 77;
    }
    Merge(dir);
    Unsorted(dir);
    Malformed(dir);
    const char* env = std::getenv("WXL_FDID_EXPORT_DIR");
    if (argc > 2 || (env && *env))
        Export(argc > 2 ? argv[2] : env);
    return test::Result();
}
