// SPDX-License-Identifier: GPL-3.0-or-later
// Retail sound kits as the client holds a kit: SoundKit and SoundKitEntry made up in memory (files, weights, volume,
// flags, distances, the client's ten files, player conditions), then, when WXL_DB2_SOUND_DIR names a folder of the
// 12.1.7 tables (the full files or a map's export), real kits of map 2706 against values read by another reader.

#include "Check.hpp"
#include "Wdc5Writer.hpp"
#include "schemas/sound/SoundKits.hpp"

#include <bit>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    using test::Check;
    using test::wdc5w::Row;
    namespace sound = wxl_db2::sound;

    uint32_t F(float v) { return std::bit_cast<uint32_t>(v); }

    /// A SoundKit row: the 16 fields of 12.1.7 in file order.
    Row KitRow(uint32_t id, uint32_t type, float volume, uint32_t flags, float minDistance, float cutoff, uint32_t advanced)
    {
        return Row{id, {type, F(volume), flags, F(minDistance), F(cutoff), 0, advanced, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}};
    }

    Row EntryRow(uint32_t id, uint32_t kit, uint32_t fdid, uint32_t frequency, float volume = 1.0f, uint32_t condition = 0)
    {
        return Row{id, {kit, fdid, frequency, F(volume), condition}, {}};
    }

    const char* Names(uint32_t fdid)
    {
        static std::string s;
        if (fdid == 99)
            return nullptr;   // no table names it
        s = "sound\\test\\" + std::to_string(fdid) + ".ogg";
        return s.c_str();
    }

    void MadeUp()
    {
        test::wdc5w::Section kits, entries;
        kits.rows = {KitRow(5, 28, 0.5f, 0x8200 | 0x20 | 0x1, 8.0f, 45.0f, 777), KitRow(282192, 3, 1.0f, 0x400, 5.0f, 20.0f, 0),
                     KitRow(40, 50, 0.8f, 0x200, 7.0f, 30.0f, 0)};
        // Kit 5: two files, the second with weight 0 and an unnamed file; kit 282192: twelve files (two past the
        // client's ten), entries out of id order in the table; kit 40: one conditional entry beside a free one.
        entries.rows = {EntryRow(10, 5, 1001, 3, 0.5f), EntryRow(11, 5, 99, 0, 1.0f)};
        for (uint32_t i = 0; i < 12; ++i)
            entries.rows.push_back(EntryRow(100 + (i == 0 ? 50 : i), 282192, 2000 + i, 1));
        entries.rows.push_back(EntryRow(300, 40, 3001, 1, 1.0f, 12345));
        entries.rows.push_back(EntryRow(301, 40, 3002, 2));
        const auto kitBytes = test::wdc5w::Write(0xA7FB0451, std::vector<uint16_t>(16, 1), std::vector<uint8_t>(16, 32), {kits});
        const auto entryBytes = test::wdc5w::Write(0x8F82FF7D, std::vector<uint16_t>(5, 1), std::vector<uint8_t>(5, 32), {entries});
        sound::KitTables t;
        std::string error;
        Check(t.LoadBytes(kitBytes.data(), kitBytes.size(), entryBytes.data(), entryBytes.size(), &error),
              ("made up: both tables decode " + error).c_str());
        Check(t.Kits() == 3 && t.Entries() == 16 && t.MaxId() == 282192, "made up: 3 kits, 16 entries, ids up to 282192");

        sound::Kit kit;
        Check(t.Find(5, kit) && kit.soundType == 28 && kit.files.size() == 2 && kit.advancedId == 777,
              "kit 5: its row and its two entries");
        sound::ClientKit c = sound::Translate(kit, &Names);
        Check(c.id == 5 && c.numFiles == 2 && c.files[0] == "sound\\test\\1001.ogg" && c.files[1] == "fdid\\99.ogg" &&
                  c.unnamed == 1,
              "kit 5: the files' paths from the name tables, the fallback name for an unnamed one");
        Check(c.frequencies[0] == 3 && c.frequencies[1] == 1, "kit 5: the entries' frequencies as weights, 0 made 1");
        Check(c.flags == (0x200 | 0x20) && c.minDistance == 8.0f && c.distanceCutoff == 45.0f,
              "kit 5: only the flags the client reads (0x20, 0x200, 0x400, 0x800), the distances as they are");
        Check(c.volume == 0.5f * 0.75f, "kit 5: the kit's volume times its entries' mean");

        Check(t.Find(282192, kit) && kit.files.size() == 12, "kit 282192: twelve entries");
        c = sound::Translate(kit, &Names);
        Check(c.numFiles == 10 && c.leftOut == 2 && c.files[0] == "sound\\test\\2001.ogg" && c.files[9] == "sound\\test\\2010.ogg",
              "kit 282192: the client's ten files, by entry id; two left out");
        Check(c.flags == 0x400 && c.volume == 1.0f, "kit 282192: varied pitch kept");

        Check(t.Find(40, kit) && (c = sound::Translate(kit, &Names)).numFiles == 1 && c.conditional == 1 &&
                  c.files[0] == "sound\\test\\3002.ogg" && c.frequencies[0] == 2,
              "kit 40: the entry under a player condition left out beside a free one");
        Check(!t.Find(6, kit) && !t.Find(0, kit), "no kit for an id the table lacks");
    }

    /// A kit id past what the client's kit array may hold (a pointer for every id up to the largest): refused.
    void DamagedId()
    {
        test::wdc5w::Section kits, entries;
        kits.rows = {KitRow(5, 28, 0.5f, 0, 8.0f, 45.0f, 0), KitRow(0x7FFFFFF0u, 3, 1.0f, 0, 5.0f, 20.0f, 0)};
        entries.rows = {EntryRow(10, 5, 1001, 1), EntryRow(11, 0x7FFFFFF0u, 1002, 1)};
        const auto kitBytes = test::wdc5w::Write(0xA7FB0451, std::vector<uint16_t>(16, 1), std::vector<uint8_t>(16, 32), {kits});
        const auto entryBytes = test::wdc5w::Write(0x8F82FF7D, std::vector<uint16_t>(5, 1), std::vector<uint8_t>(5, 32), {entries});
        sound::KitTables t;
        std::string error;
        const bool loaded = t.LoadBytes(kitBytes.data(), kitBytes.size(), entryBytes.data(), entryBytes.size(), &error);
        Check(!loaded && t.MaxId() == 0 && error.find("soundkit.db2") != std::string::npos,
              ("a kit id of 2 147 483 632: the tables refused, no id to size the client's kit array by (" + error + ")").c_str());
        kits.rows[1].id = sound::kMaxKitId;
        entries.rows[1].values[0] = sound::kMaxKitId;
        const auto edge = test::wdc5w::Write(0xA7FB0451, std::vector<uint16_t>(16, 1), std::vector<uint8_t>(16, 32), {kits});
        const auto edgeEntries = test::wdc5w::Write(0x8F82FF7D, std::vector<uint16_t>(5, 1), std::vector<uint8_t>(5, 32), {entries});
        sound::KitTables u;
        Check(u.LoadBytes(edge.data(), edge.size(), edgeEntries.data(), edgeEntries.size(), &error) && u.MaxId() == sound::kMaxKitId,
              "a kit id of 16 777 215 (the limit): loaded");
    }

    std::vector<uint8_t> ReadFile(const std::filesystem::path& p)
    {
        std::ifstream in(p, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    /// Kits of map 2706, as wowkit (wowlib) reads them from the 12.1.7 tables.
    bool Corpus()
    {
        const char* dir = std::getenv("WXL_DB2_SOUND_DIR");
        if (!dir || !*dir)
            return false;
        const auto kits = ReadFile(std::filesystem::path(dir) / "soundkit.db2");
        const auto entries = ReadFile(std::filesystem::path(dir) / "soundkitentry.db2");
        if (kits.empty() || entries.empty())
            return std::printf("skipped corpus: no soundkit.db2 / soundkitentry.db2 in %s\n", dir), false;
        sound::KitTables t;
        std::string error;
        Check(t.LoadBytes(kits.data(), kits.size(), entries.data(), entries.size(), &error),
              ("corpus: SoundKit and SoundKitEntry decode " + error).c_str());
        std::printf("     corpus: %u kits, %u entries, ids up to %u\n", t.Kits(), t.Entries(), t.MaxId());
        sound::Kit kit;
        // ZoneMusic 3108 "Undermine - Bilgewater - General": kit 282192, music, 8 files.
        const uint32_t music[] = {6684645, 6684647, 6684649, 6684651, 6684653, 6684655, 6684657, 6694685};
        bool same = t.Find(282192, kit) && kit.files.size() == 8;
        for (size_t i = 0; same && i < 8; ++i)
            same = kit.files[i].fileDataId == music[i] && kit.files[i].frequency == 1;
        std::printf("     kit 282192: %zu files, type %u, volume %g, distances %g / %g\n", kit.files.size(), kit.soundType,
                    kit.volume, kit.minDistance, kit.distanceCutoff);
        Check(same && kit.soundType == 28 && kit.volume == 1.0f && kit.minDistance == 8.0f && kit.distanceCutoff == 45.0f,
              "corpus: kit 282192 (Bilgewater music): its 8 files in entry order, type 28, volume 1, distances 8 / 45");
        const sound::ClientKit c = sound::Translate(kit, nullptr);
        Check(c.numFiles == 8 && c.flags == 0, "corpus: kit 282192 as the client's kit: 8 files, no flags");
        // SoundAmbience 2922: kit 276377, four files no listfile names, looping.
        Check(t.Find(276377, kit) && kit.files.size() == 4 && kit.files[0].fileDataId == 6391725 &&
                  kit.files[3].fileDataId == 6391731 && (sound::Translate(kit, nullptr).flags & 0x200),
              "corpus: kit 276377 (an ambience of a WMO): 4 files, looping");
        // ZoneIntroMusicTable 1655: kit 282842, one file.
        Check(t.Find(282842, kit) && kit.files.size() == 1 && kit.files[0].fileDataId == 6684657,
              "corpus: kit 282842 (the Slam Central Station intro): one file");
        // A footstep kit: 36717 (FootstepTerrainLookup, carpet), ten files, varied pitch (the full tables only: an
        // export keeps the footsteps of the client's creatures).
        if (t.Kits() > 100000)
            Check(t.Find(36717, kit) && kit.files.size() == 10 && (sound::Translate(kit, nullptr).flags & 0x400) &&
                  kit.minDistance == 8.0f && kit.distanceCutoff == 40.0f,
              "corpus: kit 36717 (footsteps on carpet): 10 files, varied pitch, distances 8 / 40");
        return true;
    }
}

int main()
{
    MadeUp();
    DamagedId();
    if (!Corpus())
        std::printf("skipped corpus: set WXL_DB2_SOUND_DIR to a folder of soundkit.db2 and soundkitentry.db2\n");
    return test::Result();
}
