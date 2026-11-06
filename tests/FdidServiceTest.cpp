// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.fdid table on the stock image: listfiles served through the client's file layer, the current map's pack
// first, then the root's, then the other maps'; the fallback name, the version 2 names and model paths back to ids.

#include "StockImage.hpp"
#include "names/FdidTable.hpp"
#include "names/PackNames.hpp"
#include "schemas/fdid/FdidResolver.hpp"

#include "wxl/offsets/CMap.hpp"
#include "wxl/offsets/free/S.hpp"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include <string>

namespace
{
    namespace off = wxl::offsets;
    using wxl::stock::Check;

    struct Open
    {
        const std::string* bytes;
        size_t at;
    };
    std::map<std::string, std::string> g_files;
    int g_open = 0;
    std::set<std::string> g_opened;   // every name asked of the file layer

    /// A FileDataID table as DB2Gen writes it (WDC1: header, two field structures, {id, offset} records, strings).
    std::string Table(std::vector<std::pair<uint32_t, std::string>> rows)
    {
        std::sort(rows.begin(), rows.end());
        std::string strings(1, '\0');
        std::string records;
        const auto put = [](std::string& to, uint32_t v) { to.append(reinterpret_cast<const char*>(&v), 4); };
        for (const auto& [id, path] : rows)
        {
            put(records, id);
            put(records, static_cast<uint32_t>(strings.size()));
            strings += path;
            strings += '\0';
        }
        std::string header(84, '\0');
        const auto set = [&](size_t at, uint32_t v) { std::memcpy(header.data() + at, &v, 4); };
        set(0, 0x31434457u);
        set(4, static_cast<uint32_t>(rows.size()));
        set(8, 2);
        set(12, 8);
        set(16, static_cast<uint32_t>(strings.size()));
        set(48, 2);
        set(52, 8);
        set(68, 48);
        return header + std::string(8, '\0') + records + strings + std::string(48, '\0');
    }

    std::string Key(const char* name)
    {
        std::string k(name);
        for (char& c : k)
            c = c == '/' ? '\\' : static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
        return k;
    }

    int32_t __stdcall OpenFile(const char* name, void** file)
    {
        g_opened.insert(Key(name));
        const auto it = g_files.find(Key(name));
        if (it == g_files.end())
            return *file = nullptr, 0;
        ++g_open;
        return *file = new Open{&it->second, 0}, 1;
    }
    uint32_t __stdcall FileSize(void* file, uint32_t* high)
    {
        if (high)
            *high = 0;
        return static_cast<uint32_t>(static_cast<Open*>(file)->bytes->size());
    }
    int32_t __stdcall ReadFile(void* file, void* to, uint32_t count, uint32_t* read, void*, uint32_t)
    {
        auto* f = static_cast<Open*>(file);
        const size_t n = std::min<size_t>(count, f->bytes->size() - f->at);
        std::memcpy(to, f->bytes->data() + f->at, n);
        f->at += n;
        if (read)
            *read = static_cast<uint32_t>(n);
        return n ? 1 : 0;
    }
    int32_t __stdcall CloseFile(void* file)
    {
        --g_open;
        delete static_cast<Open*>(file);
        return 1;
    }

    void SetMap(const char* name)
    {
        std::snprintf(reinterpret_cast<char*>(off::CMap::mapName), 256, "%s", name);
    }

    bool Is(const char* got, const char* want) { return got && std::strcmp(got, want) == 0; }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    wxl::stock::Stub(off::SFileOpenFile, reinterpret_cast<const void*>(&OpenFile));
    wxl::stock::Stub(off::SFileGetFileSize, reinterpret_cast<const void*>(&FileSize));
    wxl::stock::Stub(off::SFileReadFile, reinterpret_cast<const void*>(&ReadFile));
    wxl::stock::Stub(off::SFileCloseFile, reinterpret_cast<const void*>(&CloseFile));
    // Each listfile made unique to this run, so a cache left by an earlier run is not what is tested.
    const std::string run = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    g_files["listfile.csv"] = "1;interface/root.blp\n7;world/root/seven.wmo\n30;world/root/only_root.blp\n99;run/" + run + ".txt\n";
    g_files["world\\maps\\a\\listfile.csv"] = "7;world/a/seven.wmo\n40;world/a/only_a.m2\n41;World/A/Mixed_Case.WMO\n";
    g_files["world\\maps\\b\\listfile.csv"] = "7;world/b/seven.wmo\n50;world/b/only_b.blp\n";

    const WXL_FdidApi* api = wxl_db2::names::FdidTable();
    Check(api->structSize == sizeof(WXL_FdidApi) && api->apiVersion == 3, "the table: version 3, its size");

    // Tables, the default: ids from the DBFilesClient tables, no listfile.csv asked for at all.
    g_files["dbfilesclient\\texturefilepath.db2"] = Table({{100, "world/t/one.blp"}, {1, "interface/from_table.blp"}});
    g_files["dbfilesclient\\modelfilepath.db2"] = Table({{200, "world\\m\\hall.wmo"}, {201, "World/M/Cart.M2"}});
    g_files["world\\maps\\a\\dbfilesclient\\modelfilepath.db2"] = Table({{200, "world\\a\\hall_a.wmo"}, {210, "world\\a\\only_a.m2"}});
    SetMap("");
    Check(Is(api->Name(100), "world\\t\\one.blp") && Is(api->Name(200), "world\\m\\hall.wmo") && !api->Name(7) && !api->Name(210),
          "tables: names from TextureFilePath and ModelFilePath, '/' given as '\\', ids no table names null");
    SetMap("A");
    Check(Is(api->Name(200), "world\\a\\hall_a.wmo") && Is(api->Name(210), "world\\a\\only_a.m2") && Is(api->Name(100), "world\\t\\one.blp"),
          "map A's own tables merged over the data's: the later wins, the others still answer");
    SetMap("B");
    Check(Is(api->Name(200), "world\\a\\hall_a.wmo") && Is(api->Name(210), "world\\a\\only_a.m2"),
          "map B: the tables kept stay (one id, one name for the session)");
    char tout[260];
    Check(api->NameOr(201, "m2", tout, sizeof tout) == 1 && Is(tout, "World\\M\\Cart.M2") &&
              api->NameOr(999, "m2", tout, sizeof tout) == 0 && Is(tout, "fdid\\999.m2"),
          "tables: NameOr gives the path, else the fallback name");
    namespace fdid0 = wxl_db2::fdid;
    Check(fdid0::ResolveModelId("world/a/ONLY_A") == 210 && fdid0::ResolveModelId("world\\m\\cart") == 201 &&
              fdid0::ResolveModelId("world/t/one.blp") == 0 && fdid0::ResolveModelId("world/a/hall_a.wmo") == 200,
          "tables: model paths back to their ids");
    Check(g_opened.count("listfile.csv") == 0 && g_opened.count("world\\maps\\a\\listfile.csv") == 0,
          "tables: no listfile.csv asked of the file layer");

    // The developer fallback: the listfiles answer for the ids no table names.
    wxl_db2::names::SetListfileFallback(true);

    SetMap("");
    Check(Is(api->Name(1), "interface\\from_table.blp") && Is(api->Name(30), "world\\root\\only_root.blp"),
          "fallback on: a table's name wins over the listfile's, the listfile names the rest");
    Check(Is(api->Name(7), "world\\root\\seven.wmo") && !api->Name(40) && Is(api->Name(7), "world\\root\\seven.wmo") && !api->Name(40),
          "no map yet: the root's listfile alone, '\\' separators");
    SetMap("A");
    Check(Is(api->Name(7), "world\\a\\seven.wmo") && Is(api->Name(30), "world\\root\\only_root.blp") && Is(api->Name(40), "world\\a\\only_a.m2"),
          "map A: its own pack first, then the root's");
    SetMap("B");
    Check(Is(api->Name(7), "world\\b\\seven.wmo") && Is(api->Name(50), "world\\b\\only_b.blp") && Is(api->Name(40), "world\\a\\only_a.m2"),
          "map B: its pack first, the root's, then map A's (another map's)");
    Check(Is(api->Name(41), "World\\A\\Mixed_Case.WMO"), "the listfile's own spelling kept");

    char out[260];
    const int named = api->NameOr(50, "blp", out, sizeof out);
    const bool namedOk = named == 1 && Is(out, "world\\b\\only_b.blp");
    const int unnamed = api->NameOr(123456, "m2", out, sizeof out);
    Check(namedOk && unnamed == 0 && Is(out, "fdid\\123456.m2"), "NameOr: 1 and the path, else 0 and fdid\\<id>.<ext>");
    char small[10];
    const int cut = api->NameOr(50, "blp", small, sizeof small);
    Check(cut == 0 && Is(small, "fdid\\50.b"), "NameOr: a path past the room gives the fallback, cut and ended");
    Check(api->ResolveTexture(50) == api->Name(50) && api->ResolveModel(7) == api->Name(7) && !api->ResolveTexture(0),
          "version 2's ResolveTexture and ResolveModel: the same as Name");
    namespace fdid = wxl_db2::fdid;
    Check(fdid::ResolveModelId("world/a/ONLY_A") == 210 && fdid::ResolveModelId("World\\A\\mixed_case.wmo") == 41 &&
              fdid::ResolveModelId("world/root/seven.wmo") == 7 && fdid::ResolveModelId("world/root/only_root.blp") == 0 &&
              fdid::ResolveModelId("") == 0,
          "model paths back to their ids: any case and separator, extension optional, textures not taken");
    Check(g_open == 0, "every listfile closed after reading");
    return wxl::stock::Result();
}
