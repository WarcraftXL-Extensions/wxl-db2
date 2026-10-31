// SPDX-License-Identifier: GPL-3.0-or-later
// The FileDataID packs on made-up listfiles in a temporary folder: built, cached, reused by hash, rebuilt, ordered.

#include "Check.hpp"
#include "names/DiskFiles.hpp"
#include "names/FdidPacks.hpp"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2::names;
    using test::Check;

    std::span<const uint8_t> Bytes(const std::string& text)
    {
        return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
    }

    bool Is(const char* name, const char* expected) { return name && std::strcmp(name, expected) == 0; }

    std::string CacheOf(const char* folder, const std::string& listfile)
    {
        char path[FdidPacks::kSourceSize];
        FdidPacks::CachePath(folder, wxl::formats::Fnv1a64(Bytes(listfile)), path);
        return path;
    }

    bool OnDisk(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

    const std::string kRoot = "1;interface/a.blp\n10;world/maps/a/a.wdt\r\n7;world/root/seven.wmo\nnot a row\n;x\n12;\n";
    const std::string kRootChanged = "1;interface/a.blp\n10;world/maps/a/a_changed.wdt\n7;world/root/seven.wmo\n";
    const std::string kMap = "7;world/map/seven.wmo\n20;world/maps/m/m_1_2.adt\n";

    void BuildAndReuse(const char* folder)
    {
        wxl::mem::Account account("test.fdid");
        const std::string cache = CacheOf(folder, kRoot);
        {
            FdidPacks packs(account);
            PackInfo info;
            Check(packs.Add("listfile.csv", Bytes(kRoot), folder, info) == PackAdded::Built && info.written && info.rows == 3,
                  "first session: the index built from the listfile (3 rows of 6 lines) and written");
            Check(OnDisk(cache) && cache.find("\\fdid-") != std::string::npos && cache.ends_with(".idx"),
                  "the cache is named fdid-<FNV-1a 64 of the listfile>.idx in the cache folder");
            Check(Is(packs.Name(10), "world\\maps\\a\\a.wdt") && Is(packs.Name(1), "interface\\a.blp") && !packs.Name(12),
                  "names by id, '\\' separators, lines that are not rows left out");
            Check(account.Read().liveBytes == info.keptBytes && account.Read().fileBytes == kRoot.size(),
                  "the kept index accounted (kept bytes live, the listfile's bytes read)");
        }
        Check(account.Read().liveBytes == 0, "the packs let go: their bytes given back");
        {
            FdidPacks packs(account);
            PackInfo info;
            Check(packs.Add("listfile.csv", Bytes(kRoot), folder, info) == PackAdded::Cached && info.rows == 3 &&
                      Is(packs.Name(7), "world\\root\\seven.wmo"),
                  "second session, the same listfile: the index read from the cache");
            Check(packs.Add("World\\Maps\\B\\listfile.csv", Bytes(kRoot), folder, info) == PackAdded::Known && packs.Packs() == 1,
                  "the same listfile bytes under another name: one pack");
        }
        {
            // A cache whose header names another listfile is not used: rebuilt and written over.
            std::vector<uint8_t> bytes;
            ReadDiskFile(cache.c_str(), bytes);
            bytes[16] ^= 0xFF;
            WriteDiskFile(cache.c_str(), bytes);
            FdidPacks packs(account);
            PackInfo info;
            Check(packs.AddCached("listfile.csv", wxl::formats::Fnv1a64(Bytes(kRoot)), kRoot.size(), folder, info) == PackAdded::NoCache,
                  "a cache whose header's source hash differs: not reused");
            Check(packs.Add("listfile.csv", Bytes(kRoot), folder, info) == PackAdded::Built && info.written,
                  "then built again and written over");
            FdidPacks again(account);
            Check(again.Add("listfile.csv", Bytes(kRoot), folder, info) == PackAdded::Cached, "and the rewritten cache reused");
        }
        {
            FdidPacks packs(account);
            PackInfo info;
            Check(packs.Add("listfile.csv", Bytes(kRootChanged), folder, info) == PackAdded::Built &&
                      Is(packs.Name(10), "world\\maps\\a\\a_changed.wdt") && OnDisk(CacheOf(folder, kRootChanged)) && OnDisk(cache),
                  "the listfile changed: a new index built under its own hash, the old cache left");
        }
    }

    void TwoPacks(const char* folder)
    {
        wxl::mem::Account account("test.fdid.two");
        FdidPacks packs(account);
        PackInfo map, root;
        packs.Add("World\\Maps\\M\\listfile.csv", Bytes(kMap), folder, map);
        packs.Add("listfile.csv", Bytes(kRoot), folder, root);
        Check(packs.Packs() == 2 && Is(packs.Name(7), "world\\map\\seven.wmo") && Is(packs.Name(10), "world\\maps\\a\\a.wdt") &&
                  Is(packs.Name(20), "world\\maps\\m\\m_1_2.adt"),
              "two packs: the first naming an id wins, the others still answer");
        const char* const rootFirst[] = {"LISTFILE.CSV"};
        packs.Order(rootFirst);
        Check(Is(packs.Name(7), "world\\root\\seven.wmo") && Is(packs.Name(20), "world\\maps\\m\\m_1_2.adt"),
              "reordered (names without case): the root pack first, the map's after it");
        Check(packs.Has("world\\maps\\m\\LISTFILE.csv") && !packs.Has("World\\Maps\\N\\listfile.csv"), "packs known by their listfile");
        Check(account.Read().liveBytes == map.keptBytes + root.keptBytes, "both packs accounted");

        char name[260];
        Check(packs.NameOrFallback(20, "adt", name, sizeof name) && std::strcmp(name, "world\\maps\\m\\m_1_2.adt") == 0,
              "NameOrFallback: a named id gives the listfile's path");
        Check(!packs.NameOrFallback(4294967295u, "adt", name, sizeof name) && std::strcmp(name, "fdid\\4294967295.adt") == 0,
              "NameOrFallback: an id no pack names gives fdid\\<id>.<ext> and false");
        char small[8];
        Check(!packs.NameOrFallback(20, "adt", small, sizeof small) && std::strcmp(small, "fdid\\20") == 0,
              "NameOrFallback: a path past the room gives the fallback, cut to the room and ended");

        for (int i = 0; packs.Packs() < FdidPacks::kPacks; ++i)
        {
            const std::string more = std::to_string(1000 + i) + ";more/" + std::to_string(i) + ".m2\n";
            packs.Add(("pack" + std::to_string(i)).c_str(), Bytes(more), nullptr, map);
        }
        Check(packs.Add("one too many", Bytes(std::string("5;five\n")), nullptr, map) == PackAdded::Full &&
                  packs.Packs() == FdidPacks::kPacks,
              "bounded: past 8 packs a listfile is left out");
    }

    void NoFolder()
    {
        wxl::mem::Account account("test.fdid.none");
        FdidPacks packs(account);
        PackInfo info;
        Check(packs.Add("listfile.csv", Bytes(kMap), nullptr, info) == PackAdded::Built && !info.written &&
                  Is(packs.Name(20), "world\\maps\\m\\m_1_2.adt"),
              "without a cache folder: built, kept, not written");
        const std::string a = kRoot.substr(0, 17), b = kRoot.substr(17);
        Check(Fnv1a64Piece(Fnv1a64Piece(kFnvStart, Bytes(a)), Bytes(b)) == wxl::formats::Fnv1a64(Bytes(kRoot)),
              "the hash read in pieces is the hash of the whole listfile");
    }
}

int main()
{
    char temp[MAX_PATH];
    GetTempPathA(sizeof temp, temp);
    char folder[MAX_PATH];
    std::snprintf(folder, sizeof folder, "%swxl-fdid-test-%lu", temp, GetCurrentProcessId());
    MakeFolder(folder);
    char cache[MAX_PATH];
    std::snprintf(cache, sizeof cache, "%s\\cache", folder);

    BuildAndReuse(cache);
    TwoPacks(cache);
    NoFolder();

    WIN32_FIND_DATAA found;
    char pattern[MAX_PATH], path[MAX_PATH];
    std::snprintf(pattern, sizeof pattern, "%s\\*", cache);
    if (HANDLE h = FindFirstFileA(pattern, &found); h != INVALID_HANDLE_VALUE)
    {
        do
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                std::snprintf(path, sizeof path, "%s\\%s", cache, found.cFileName), DeleteFileA(path);
        while (FindNextFileA(h, &found));
        FindClose(h);
    }
    RemoveDirectoryA(cache);
    RemoveDirectoryA(folder);
    return test::Result();
}
