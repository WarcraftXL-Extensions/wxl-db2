// SPDX-License-Identifier: GPL-3.0-or-later
// The tables' texts in the client's locale (table/TableLocale.hpp): the locale's path, the header's locale field, and,
// on real files (WXL_DB2_LOCALE_EN and WXL_DB2_LOCALE_FR: two dbfilesclient folders, enUS and frFR, each with
// chrraces.db2), a table read from DBFilesClient\frFR\ first, the plain file when its header names another locale, and
// the plain file for an enUS client. The real-file checks are skipped without the folders.

#include "table/Db2Table.hpp"
#include "table/TableLocale.hpp"
#include "tables/RetailRaces.hpp"

#include "Check.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    std::vector<std::string> g_lines;

    void Collect(bool, const char* text) { g_lines.emplace_back(text); }

    bool Logged(const std::string& part)
    {
        for (const std::string& line : g_lines)
            if (line.find(part) != std::string::npos)
                return true;
        return false;
    }

    std::vector<uint8_t> Header(const char* magic, uint32_t locale)
    {
        const bool five = std::memcmp(magic, "WDC5", 4) == 0;
        std::vector<uint8_t> b(five ? 204 : 72, 0);
        std::memcpy(b.data(), magic, 4);
        const size_t at = five ? 4 + 4 + 128 + 32 : 4 + 32;
        std::memcpy(b.data() + at, &locale, 4);
        return b;
    }

    /// A race's name in chrraces.db2 as Table::Load reads it from the current folder.
    std::string RaceName(uint32_t id)
    {
        Table t;
        const Definition d{"ChrRaces", tables::kRetailChrRacesFile, tables::kRetailChrRacesLayout, tables::kRetailChrRacesFields};
        std::string error;
        if (!t.Load(d, &error))
            return "load failed: " + error;
        const wdc5::Row* row = t.Find(id);
        const char* s = row ? t.String(*row, "Name_lang") : nullptr;
        return s ? s : "";
    }

    void Copy(const fs::path& from, const fs::path& to)
    {
        fs::create_directories(to.parent_path());
        fs::copy_file(from, to, fs::copy_options::overwrite_existing);
    }
}

int main()
{
    // Pure checks.
    Check(locale::LocalizedPath("DBFilesClient\\chrraces.db2", "frFR") == "DBFilesClient\\frFR\\chrraces.db2",
          "locale path: the locale's folder before the file name");
    Check(locale::LocalizedPath("chrraces.db2", "deDE") == "deDE\\chrraces.db2", "locale path: a bare name");
    Check(locale::Index("enUS") == 0 && locale::Index("frFR") == 2 && locale::Index("ruRU") == 8 && locale::Index("enGB") == -1,
          "locale index: the client's order");
    uint32_t value = 0;
    {
        const auto five = Header("WDC5", 0x4);
        const auto three = Header("WDC3", 0x1);
        Check(locale::HeaderLocale(five.data(), five.size(), value) && value == 0x4, "header locale: WDC5");
        Check(locale::HeaderLocale(three.data(), three.size(), value) && value == 0x1, "header locale: WDC3");
        Check(!locale::HeaderLocale(five.data(), 100, value), "header locale: a short file refused");
        std::string why;
        Check(locale::Accept(five.data(), five.size(), "frFR", &why), "accept: a frFR header in frFR");
        Check(!locale::Accept(three.data(), three.size(), "frFR", &why) && why.find("0x1") != std::string::npos,
              "accept: an enUS header refused in frFR, with its locale");
    }
    locale::Configure(false, &Collect);
    Check(locale::Current().empty(), "off: no locale (the client is never read)");

    const char* en = std::getenv("WXL_DB2_LOCALE_EN");
    const char* fr = std::getenv("WXL_DB2_LOCALE_FR");
    if (!en || !*en || !fr || !*fr)
    {
        std::printf("skip: WXL_DB2_LOCALE_EN / WXL_DB2_LOCALE_FR not set\n");
        test::Result();
        return 77;
    }

    const fs::path root = fs::temp_directory_path() / "wxl-db2-locale-test";
    fs::remove_all(root);
    Copy(fs::path(en) / "chrraces.db2", root / "DBFilesClient" / "chrraces.db2");
    const fs::path before = fs::current_path();
    fs::current_path(root);

    // No frFR file: a host process has no archives to look in (the client's SFile), so that case is the game's (its log
    // line "in enUS (no DBFilesClient\frFR\...)"); every case below finds a loose file first.
    Copy(fs::path(fr) / "chrraces.db2", root / "DBFilesClient" / "frFR" / "chrraces.db2");
    locale::SetLocaleForTest("frFR");
    Check(RaceName(1) == "Humain", "frFR: the race's name from DBFilesClient\\frFR\\");
    Check(RaceName(32) == "Kultirassien" && RaceName(37) == "M\xC3\xA9" "cagnome", "frFR: races 32 and 37 (UTF-8)");
    Check(Logged("DBFilesClient\\chrraces.db2 read in frFR"), "frFR: logged");

    locale::SetLocaleForTest("enUS");
    Check(RaceName(1) == "Human", "enUS: the plain file");

    // A frFR folder holding an enUS file (a stale or wrong copy): refused by its header, the plain file read.
    Copy(fs::path(en) / "chrraces.db2", root / "DBFilesClient" / "frFR" / "chrraces.db2");
    g_lines.clear();
    locale::SetLocaleForTest("frFR");
    Check(RaceName(1) == "Human", "frFR folder with an enUS header: the plain file");
    Check(Logged("refused: header locale 0x1, frFR is 0x4"), "frFR folder with an enUS header: logged");

    locale::SetLocaleForTest(nullptr);
    fs::current_path(before);
    fs::remove_all(root);
    return test::Result();
}
