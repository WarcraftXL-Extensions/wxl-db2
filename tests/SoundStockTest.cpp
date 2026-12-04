// SPDX-License-Identifier: GPL-3.0-or-later
// The sound tables and the retail kits beside Wow.exe's own code (the stock image):
//  - each sound table's replaced load gives Wow.exe's own table from a .dbc alone, and beside a retail DB2 keeps the
//    .dbc's rows as Wow.exe loads them and adds the others (WXL_DB2_SOUND_DBC: the client's .dbc files,
//    WXL_DB2_SOUND_DIR: the 12.1.7 tables, full or a map's export; made-up files without them);
//  - TerrainType's added rows are found by their id as the client finds a row (its generated id);
//  - the footstep caches stay in bounds (no TerrainType sound, no lookup terrain sound past TerrainTypeSounds);
//  - SI2::GetSoundKitDef replaced: an id of the client's kits answers its own kit, a retail id a kit built once into
//    the client's own array (files, weights, volume, flags, distances), an unknown id none, the intro delays widened.

#include "LiquidFixture.hpp"
#include "Wdc5Writer.hpp"
#include "schemas/sound/KitServer.hpp"
#include "schemas/sound/SoundKits.hpp"
#include "tables/SoundTables.hpp"
#include "tables/TableTexts.hpp"
#include "tables/gen/TerrainTypeBinding.gen.hpp"
#include "tables/gen/ZoneMusicBinding.gen.hpp"

#include "wxl/offsets/SI2.hpp"

#include <bit>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace test
{
    using namespace wxl_db2::client;
    template <> inline bool IsString<ZoneMusicRec>(size_t at) { return at == offsetof(ZoneMusicRec, m_setName); }
    template <> inline bool IsString<SoundAmbienceRec>(size_t) { return false; }
    template <> inline bool IsString<ZoneIntroMusicTableRec>(size_t at) { return at == offsetof(ZoneIntroMusicTableRec, m_name); }
    template <> inline bool IsString<TerrainTypeRec>(size_t at) { return at == offsetof(TerrainTypeRec, m_terrainDesc); }
    template <> inline bool IsString<TerrainTypeSoundsRec>(size_t) { return false; }
    template <> inline bool IsString<FootstepTerrainLookupRec>(size_t) { return false; }
}

namespace
{
    using namespace test;
    using namespace wxl_db2::client;
    namespace tables = wxl_db2::tables;
    namespace sound = wxl_db2::sound;
    using tables::SoundTable;
    using test::wdc5w::Row;

    /// Per table: the record, Wow.exe's Load and LoadRecords (its vtable's fourth slot), the files.
    struct Spec
    {
        SoundTable table;
        uintptr_t load;
        uintptr_t loadRecords;
        const char* dbc;
        const char* db2;
        const char* name;
    };

    constexpr Spec kSpecs[] = {
        {SoundTable::ZoneMusic, 0x006571D0, 0x00662CF0, "dbfilesclient\\zonemusic.dbc", "dbfilesclient\\zonemusic.db2", "ZoneMusic"},
        {SoundTable::SoundAmbience, 0x0064D190, 0x0065F830, "dbfilesclient\\soundambience.dbc", "dbfilesclient\\soundambience.db2", "SoundAmbience"},
        {SoundTable::ZoneIntroMusicTable, 0x00656F80, 0x00662BE0, "dbfilesclient\\zoneintromusictable.dbc", "dbfilesclient\\zoneintromusictable.db2", "ZoneIntroMusicTable"},
        // TerrainType's LoadRecords numbers the rows (its generated id, 0x00661560).
        {SoundTable::TerrainType, 0x00653320, 0x00661560, "dbfilesclient\\terraintype.dbc", "dbfilesclient\\terraintype.db2", "TerrainType"},
        // Folded LoadRecords, read from the tables' vtables (0x00A28F54, 0x00A27A24).
        {SoundTable::TerrainTypeSounds, 0x00653570, 0x00661680, "dbfilesclient\\terraintypesounds.dbc", "dbfilesclient\\terraintypesounds.db2", "TerrainTypeSounds"},
        {SoundTable::FootstepTerrainLookup, 0x0063F9D0, 0x0065E240, "dbfilesclient\\footstepterrainlookup.dbc", "dbfilesclient\\footstepterrainlookup.db2", "FootstepTerrainLookup"},
    };

    template <class R>
    using T = test::Table<WowClientDB_Sound<R>>;

    /// A row by id as the client's GetRecord finds it (its index).
    template <class Db>
    auto Rec(const Db& d, int32_t id) -> decltype(d.m_records)
    {
        return d.m_recordsById && id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
    }

    template <class R>
    void WowLoad(const Spec& s, T<R>& t)
    {
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(s.load)(&t.db, nullptr, "test", 1);
    }

    template <class R>
    void NativeLoad(const Spec& s, T<R>& t)
    {
        tables::LoadSoundTable(s.table, &t.db, "test", 1);
    }

    std::vector<uint8_t> ReadFile(const std::filesystem::path& p)
    {
        std::ifstream in(p, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    /// A file of `dir` by its name in any case ("" when absent).
    std::vector<uint8_t> FileIn(const char* dir, const std::string& name)
    {
        if (!dir || !*dir)
            return {};
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        {
            std::string n = e.path().filename().string();
            for (char& c : n)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (n == name)
                return ReadFile(e.path());
        }
        return {};
    }

    /// One table: Wow.exe's load of the .dbc against the replaced one (alone, then beside the DB2).
    template <class R, class F>
    void TableCase(const Spec& s, const std::vector<uint8_t>& dbc, const std::vector<uint8_t>& db2, F extra)
    {
        files::g_files.clear();
        files::g_files[s.dbc] = dbc;
        std::unique_ptr<T<R>> wow(new T<R>(s.loadRecords)), alone(new T<R>(s.loadRecords)), joined(new T<R>(s.loadRecords));
        WowLoad(s, *wow);
        NativeLoad(s, *alone);
        std::string why;
        Check(Same(*wow, *alone, DbcStrings(dbc), why) && wow->db.m_numRecords > 0,
              (std::string(s.name) + ": the .dbc alone loads as Wow.exe loads it " + why).c_str());
        if (db2.empty())
            return;
        files::g_files[s.db2] = db2;
        NativeLoad(s, *joined);
        const tables::Report& r = tables::SoundTableReport(s.table);
        Check(r.outcome == tables::Outcome::Loaded && r.stockRows == uint32_t(wow->db.m_numRecords) &&
                  SameStock(*wow, *joined, DbcStrings(dbc), why),
              (std::string(s.name) + ": beside the DB2 the .dbc's rows stay as Wow.exe loads them " + why).c_str());
        std::printf("     %s: %u rows of the .dbc, %u added, %u retail rows of its ids left out\n", s.name, r.stockRows,
                    r.addedRows, r.shadowedRows);
        extra(*wow, *joined);
    }

    uint32_t F(float v) { return std::bit_cast<uint32_t>(v); }

    // Made-up files when no folders are given: a 3.3.5 shape and a retail one.
    std::vector<uint8_t> Dbc(uint32_t columns, const std::vector<std::vector<uint32_t>>& rows, int text = -1)
    {
        std::string strings(1, '\0');
        std::vector<uint8_t> out(20);
        for (const auto& row : rows)
            for (uint32_t c = 0; c < columns; ++c)
            {
                uint32_t v = c < row.size() ? row[c] : 0;
                if (int(c) == text)
                    v = uint32_t(strings.size()), strings += "row " + std::to_string(row[0]), strings += '\0';
                out.insert(out.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4);
            }
        const uint32_t head[5] = {0x43424457, uint32_t(rows.size()), columns, columns * 4, uint32_t(strings.size())};
        std::memcpy(out.data(), head, sizeof head);
        out.insert(out.end(), strings.begin(), strings.end());
        return out;
    }

    void Tables()
    {
        const char* dbcDir = std::getenv("WXL_DB2_SOUND_DBC");
        const char* db2Dir = std::getenv("WXL_DB2_SOUND_DIR");
        const bool real = dbcDir && *dbcDir && !FileIn(dbcDir, "zonemusic.dbc").empty();
        auto dbcOf = [&](const Spec& s, std::vector<uint8_t> madeUp) {
            return real ? FileIn(dbcDir, std::filesystem::path(s.dbc).filename().string()) : madeUp;
        };
        auto db2Of = [&](const Spec& s, std::vector<uint8_t> madeUp) {
            auto f = FileIn(db2Dir, std::filesystem::path(s.db2).filename().string());
            return f.empty() ? madeUp : f;
        };
        std::printf("     tables: %s .dbc, %s DB2\n", real ? "the client's" : "made-up",
                    FileIn(db2Dir, "zonemusic.db2").empty() ? "made-up" : "real");

        // ZoneMusic: 3108 (Bilgewater) plays kit 282192 by day and night.
        test::wdc5w::Section zm;
        zm.rows = {Row{1, {0, 1000, 1000, 2000, 2000, 9, 9}, {{0, "shadowed"}}},
                   Row{3108, {0, 180000, 180000, 300000, 300000, 282192, 282192}, {{0, "Bilgewater"}}}};
        TableCase<ZoneMusicRec>(kSpecs[0], dbcOf(kSpecs[0], Dbc(8, {{1, 0, 5, 5, 6, 6, 100, 101}}, 1)),
            db2Of(kSpecs[0], test::wdc5w::Write(wxl_db2::bindings::kZoneMusic.layout, {1, 2, 2, 2}, {32, 32, 32, 32}, {zm})),
            [](auto& wow, auto& t) {
                const ZoneMusicRec* own = Rec(t.db, 1);
                const ZoneMusicRec* bilge = Rec(t.db, 3108);
                Check(own && own->m_sounds[0] == Rec(wow.db, 1)->m_sounds[0], "ZoneMusic: id 1 the client's own row");
                Check(bilge && bilge->m_sounds[0] == 282192 && bilge->m_sounds[1] == 282192 &&
                          bilge->m_silenceIntervalMin[0] == 180000 && bilge->m_silenceIntervalMax[0] == 300000,
                      "ZoneMusic: 3108 added, its kits and silences as retail numbers them");
            });

        TableCase<SoundAmbienceRec>(kSpecs[1], dbcOf(kSpecs[1], Dbc(3, {{21, 5, 6}})), db2Of(kSpecs[1], {}),
            [](auto&, auto& t) {
                const SoundAmbienceRec* a = Rec(t.db, 2922);
                Check(!a || (a->m_ambienceID[0] == 276377), "SoundAmbience: 2922 (when present) plays kit 276377");
            });
        TableCase<ZoneIntroMusicTableRec>(kSpecs[2], dbcOf(kSpecs[2], Dbc(5, {{61, 0, 7, 1, 5}}, 1)), db2Of(kSpecs[2], {}),
            [](auto&, auto& t) {
                const ZoneIntroMusicTableRec* i = Rec(t.db, 1655);
                if (i)
                    std::printf("     1655: %s sound %d priority %d delay %d\n", tables::TextOf(i->m_name), i->m_soundID, i->m_priority,
                                i->m_minDelayMinutes);
                Check(!i || (i->m_soundID == 282842 && i->m_minDelayMinutes == 60),
                      "ZoneIntroMusicTable: 1655 (when present) plays kit 282842, 60 minutes apart");
            });

        // TerrainType: the client's rows 0..11 numbered by row; retail 23 (Twiggy) found at 23.
        test::wdc5w::Section tt;
        tt.rows = {Row{2, {0, 0, 0, 3, 0}, {{0, "Stone, retail"}}}, Row{23, {0, 0, 0, 15, 0}, {{0, "Twiggy"}}},
                   Row{131, {0, 0, 0, 20, 0}, {{0, "Carpet"}}}};
        std::vector<std::vector<uint32_t>> stockTypes;
        for (uint32_t i = 0; i < 12; ++i)
            stockTypes.push_back({i, 0, 0, 0, i ? i : 1, 0});
        TableCase<TerrainTypeRec>(kSpecs[3], dbcOf(kSpecs[3], Dbc(6, stockTypes, 1)),
            db2Of(kSpecs[3], test::wdc5w::Write(wxl_db2::bindings::kTerrainType.layout, {1, 1, 1, 1, 1}, {32, 32, 32, 32, 32}, {tt})),
            [](auto& wow, auto& t) {
                const TerrainTypeRec* twiggy = Rec(t.db, 23);
                const TerrainTypeRec* carpet = Rec(t.db, 131);
                Check(twiggy && twiggy->m_terrainID == 23 && twiggy->m_generatedID == 23 && twiggy->m_soundID == 15 &&
                          std::string(tables::TextOf(twiggy->m_terrainDesc)) == "Twiggy",
                      "TerrainType: retail 23 found at 23 (generated id = id), its sound 15");
                Check(carpet && carpet->m_generatedID == 131 && carpet->m_soundID == 20, "TerrainType: retail 131 at 131");
                Check(Rec(t.db, 2) == t.db.m_records + 2 && Rec(t.db, 2)->m_generatedID == Rec(wow.db, 2)->m_generatedID,
                      "TerrainType: id 2 the client's own row (its generated id)");
            });
        TableCase<TerrainTypeSoundsRec>(kSpecs[4], dbcOf(kSpecs[4], Dbc(1, {{1}, {2}, {3}, {4}, {5}, {6}, {7}, {8}, {9}, {10}})),
            db2Of(kSpecs[4], {}), [](auto&, auto& t) {
                Check(t.db.m_maxID >= 10, "TerrainTypeSounds: the client's ids kept, the slots at least 11");
            });
        TableCase<FootstepTerrainLookupRec>(kSpecs[5], dbcOf(kSpecs[5], Dbc(5, {{21, 8, 2, 15168, 1063}})), db2Of(kSpecs[5], {}),
            [](auto& wow, auto& t) {
                Check(Rec(t.db, 21)->m_soundID == Rec(wow.db, 21)->m_soundID, "FootstepTerrainLookup: id 21 the client's own row");
            });
    }

    /// The three footstep tables as the client loads them (real files when given), then the bounds kept.
    void Footsteps()
    {
        const char* dbcDir = std::getenv("WXL_DB2_SOUND_DBC");
        const char* db2Dir = std::getenv("WXL_DB2_SOUND_DIR");
        files::g_files.clear();
        for (int i = 3; i < 6; ++i)
        {
            const auto name = std::filesystem::path(kSpecs[i].dbc).filename().string();
            files::g_files[kSpecs[i].dbc] = FileIn(dbcDir, name);
            if (files::g_files[kSpecs[i].dbc].empty())
                files::g_files.erase(kSpecs[i].dbc);
            auto db2 = FileIn(db2Dir, std::filesystem::path(kSpecs[i].db2).filename().string());
            if (!db2.empty())
                files::g_files[kSpecs[i].db2] = db2;
        }
        if (files::g_files.size() < 3)
            return (void)std::printf("skipped footsteps on real tables: set WXL_DB2_SOUND_DBC and WXL_DB2_SOUND_DIR\n");
        std::unique_ptr<T<TerrainTypeRec>> types(new T<TerrainTypeRec>(kSpecs[3].loadRecords));
        std::unique_ptr<T<TerrainTypeSoundsRec>> sounds(new T<TerrainTypeSoundsRec>(kSpecs[4].loadRecords));
        std::unique_ptr<T<FootstepTerrainLookupRec>> lookups(new T<FootstepTerrainLookupRec>(kSpecs[5].loadRecords));
        NativeLoad(kSpecs[3], *types), NativeLoad(kSpecs[4], *sounds), NativeLoad(kSpecs[5], *lookups);
        const tables::FootstepCheck c = tables::KeepFootstepsInBounds(types->db, sounds->db, lookups->db);
        // What SI2::InitFootstepSounds then writes and GetFootstepSound reads, each index against the slots.
        bool inside = true;
        for (int32_t r = 0; r < lookups->db.m_numRecords; ++r)
            inside &= lookups->db.m_records[r].m_terrainSoundID < c.soundSlots;
        for (int32_t i = 0; i <= types->db.m_maxID - types->db.m_minID; ++i)
            if (const TerrainTypeRec* t = types->db.m_recordsById[i])
                inside &= t->m_soundID >= 0 && t->m_soundID < c.soundSlots;
        Check(inside, "footsteps: every index the client writes or reads lies within TerrainTypeSounds' slots");
        Check(c.soundSlots >= 21 && c.typesHidden == 0 && c.lookupsLeftOut == 0,
              "footsteps: the retail tables need no row left out (21 slots: sounds 1-20)");
        Check(Rec(types->db, 25) && Rec(types->db, 25)->m_soundID == 17, "footsteps: Mud / Lava (25) plays terrain sound 17");
        std::printf("     footsteps: %d slots, %d terrain types, %d lookups\n", c.soundSlots, types->db.m_numRecords,
                    lookups->db.m_numRecords);
    }

    /// Made-up rows past the slots: left out, the others untouched.
    void FootstepBounds()
    {
        TerrainTypeRec typeRows[3] = {{0, nullptr, 0, 0, 1, 0, 0}, {1, nullptr, 0, 0, 99, 0, 1}, {2, nullptr, 0, 0, -3, 0, 2}};
        TerrainTypeRec* byId[3] = {&typeRows[0], &typeRows[1], &typeRows[2]};
        TerrainTypeSoundsRec soundRows[2] = {{1}, {10}};
        FootstepTerrainLookupRec lookupRows[3] = {{1, 8, 10, 5, 6}, {2, 8, 11, 7, 8}, {3, 8, -1, 9, 9}};
        WowClientDB_Sound<TerrainTypeRec> types{};
        WowClientDB_Sound<TerrainTypeSoundsRec> sounds{};
        WowClientDB_Sound<FootstepTerrainLookupRec> lookups{};
        types.m_loaded = 1, types.m_numRecords = 3, types.m_minID = 0, types.m_maxID = 2, types.m_records = typeRows,
        types.m_recordsById = byId;
        sounds.m_loaded = 1, sounds.m_numRecords = 2, sounds.m_minID = 1, sounds.m_maxID = 10, sounds.m_records = soundRows;
        lookups.m_loaded = 1, lookups.m_numRecords = 3, lookups.m_records = lookupRows;
        const tables::FootstepCheck c = tables::KeepFootstepsInBounds(types, sounds, lookups);
        Check(c.soundSlots == 11 && c.typesHidden == 2 && !byId[1] && !byId[2] && byId[0] == &typeRows[0],
              "bounds: TerrainType rows with a sound past the 11 slots (or negative) leave the index, the others stay");
        Check(c.lookupsLeftOut == 1 && lookupRows[0].m_terrainSoundID == 10 && lookupRows[1].m_terrainSoundID == -1 &&
                  lookupRows[2].m_terrainSoundID == -1,
              "bounds: a lookup past the slots takes -1 (the client skips it), one in bounds and a -1 stay");
    }

    void* __cdecl Calloc(size_t n, size_t size) { return std::calloc(n, size); }
    int32_t __stdcall OpenFile(const char* name, void** result) { return files::OpenEx(nullptr, name, 0, result); }

    void Kits()
    {
        // The retail tables, made up: kit 282192 (two files), kit 40 (looping ambience); ids up to 300000.
        test::wdc5w::Section kits, entries;
        kits.rows = {Row{282192, {28, F(1.0f), 0, F(8.0f), F(45.0f), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}},
                     Row{40, {50, F(0.5f), 0x200, F(7.0f), F(30.0f), 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}},
                     Row{1174, {3, F(0.2f), 0x400, F(5.0f), F(20.0f), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}},
                     Row{300000, {1, F(1.0f), 0, F(1.0f), F(2.0f), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {}}};
        entries.rows = {Row{1, {282192, 6684645, 1, F(1.0f), 0}, {}}, Row{2, {282192, 6684647, 1, F(1.0f), 0}, {}},
                        Row{3, {40, 537343, 1, F(1.0f), 0}, {}}, Row{4, {1174, 561421, 1, F(1.0f), 0}, {}}};
        files::g_files.clear();
        files::g_files["dbfilesclient\\soundkit.db2"] =
            test::wdc5w::Write(0xA7FB0451, std::vector<uint16_t>(16, 1), std::vector<uint8_t>(16, 32), {kits});
        files::g_files["dbfilesclient\\soundkitentry.db2"] =
            test::wdc5w::Write(0x8F82FF7D, std::vector<uint16_t>(5, 1), std::vector<uint8_t>(5, 32), {entries});

        // The client's kits as InitSoundKitLookup leaves them: SoundEntries' ids up to 18019, kit 1174 its own.
        auto& kitArray = *reinterpret_cast<sound::ClientArray*>(0x00B4AD3C);
        auto& intro = *reinterpret_cast<sound::ClientArray*>(wxl::offsets::SI2::sm_aIntroMusicNextValidPlayTime);
        kitArray.alloc = kitArray.count = 18020;
        kitArray.data = static_cast<void**>(files::Alloc(18020 * sizeof(void*), nullptr, 0, 0));
        std::memset(kitArray.data, 0, 18020 * sizeof(void*));
        static sound::VSoundKitDef own{};
        own.m_id = 1174;
        own.m_numFiles = 1;
        kitArray.data[1174] = &own;
        intro.alloc = intro.count = 18020;
        intro.data = static_cast<void**>(files::Alloc(18020 * sizeof(void*), nullptr, 0, 0));
        std::memset(intro.data, 0, 18020 * sizeof(void*));

        Check(sound::GetSoundKitDef(1174) == &own, "kits: an id of the client's SoundEntries answers its own kit, not retail's");
        Check(!sound::GetSoundKitDef(0) && !sound::GetSoundKitDef(-5), "kits: no kit for 0 or a negative id");
        sound::VSoundKitDef* bilge = sound::GetSoundKitDef(282192);
        Check(bilge && bilge->m_id == 282192 && bilge->m_numFiles == 2 && std::string(bilge->m_files[0]) == "fdid\\6684645.ogg" &&
                  std::string(bilge->m_files[1]) == "fdid\\6684647.ogg" && !bilge->m_files[2],
              "kits: retail 282192 built with its two files (no name table: the fallback names)");
        Check(bilge && bilge->m_frequencies[0] == 1 && bilge->m_frequencies[1] == 1 && bilge->m_volume == 1.0f &&
                  bilge->m_minDistance == 8.0f && bilge->m_distanceCutoff == 45.0f && bilge->m_flags == 0,
              "kits: weights, volume, distances and flags from SoundKit and its entries");
        Check(bilge && bilge->m_lastIndex == -1 && bilge->m_pendingIndex == -1 && bilge->m_downloadPending == 0 &&
                  bilge->m_advancedId == 0 && !bilge->m_advanced && !bilge->m_soundGroup && !bilge->m_loadSoundGroup &&
                  bilge->m_name && std::string(bilge->m_name) == "SoundKit 282192",
              "kits: the client's constructor's state, no advanced row, no groups before the engine is up, a name");
        Check(kitArray.count == 300001 && kitArray.data[282192] == bilge && kitArray.data[1174] == &own &&
                  !kitArray.data[18019] && !kitArray.data[300000],
              "kits: the client's array widened once to the largest retail id, its own kits kept, the new slots empty");
        Check(intro.count == kitArray.count && !intro.data[282192], "kits: the intro delays widened with it, zero");
        Check(sound::GetSoundKitDef(282192) == bilge && sound::ServedKits() == 1, "kits: a kit built once");
        sound::VSoundKitDef* amb = sound::GetSoundKitDef(40);
        Check(amb && amb->m_flags == 0x200 && amb->m_volume == 0.5f && amb->m_advancedId == 0,
              "kits: retail 40 below the client's largest id, built into its empty slot, looping kept, no advanced row");
        Check(!sound::GetSoundKitDef(41) && !sound::GetSoundKitDef(41) && sound::UnknownKits() == 1 &&
                  !sound::GetSoundKitDef(400000) && sound::UnknownKits() == 2,
              "kits: an id no table holds answers none, asked for once");
        intro.count = 18020;   // what SI2::InitZoneIntros leaves when the game starts again
        sound::WidenIntroDelays();
        Check(intro.count == kitArray.count, "kits: the intro delays widened again after InitZoneIntros");
    }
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
    files::Install();
    wxl::stock::Stub(0x00416A56, reinterpret_cast<const void*>(&Calloc));   // the client's CRT calloc
    wxl::stock::Stub(wxl::offsets::SFileOpenFile, reinterpret_cast<const void*>(&OpenFile));
    Tables();
    Footsteps();
    FootstepBounds();
    Kits();
    return wxl::stock::Result();
}
