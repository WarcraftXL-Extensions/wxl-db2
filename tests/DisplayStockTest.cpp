// SPDX-License-Identifier: GPL-3.0-or-later
// The display tables and Emotes beside Wow.exe's own code (the stock image), on real files:
//  - each table's replaced load gives Wow.exe's own table from the client's .dbc alone (WXL_DB2_DISPLAY_DBC: the
//    client's DBFilesClient folder), and beside a retail DB2 (WXL_DB2_DISPLAY_DIR: an export's dbfilesclient folder,
//    with its TextureFilePath, ModelFilePath and TextureFileData tables) keeps the .dbc's rows as Wow.exe loads them and
//    adds the others;
//  - the added rows hold what the client reads: a creature's model, scale and skins (base names, the model's folder
//    is the client's), a model's path, an extra row's race, sex and baked texture (the HD one when set), a game
//    object's model and box, an emote's animation and sound;
//  - the added rows the client could not draw leave the index (an extra row of a race ChrRaces lacks; a display
//    whose model is missing), a display whose extra row went keeps none.
// Skipped (77) without the two folders.

#include "LiquidFixture.hpp"
#include "tables/DisplayTables.hpp"
#include "table/Db2Table.hpp"
#include "tables/RaceClassTables.hpp"
#include "tables/RaceRecords.hpp"
#include "tables/RaceTables.hpp"
#include "native/Natives.hpp"

#include "wxl/offsets/WowClientDB_Common.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace test
{
    using namespace wxl_db2::gen;
    template <> inline bool IsString<CreatureDisplayInfoRec>(size_t at) { return at >= 0x18 && at <= 0x24; }
    template <> inline bool IsString<CreatureDisplayInfoExtraRec>(size_t at) { return at == 0x50; }
    template <> inline bool IsString<CreatureModelDataRec>(size_t at) { return at == 0x8; }
    template <> inline bool IsString<GameObjectDisplayInfoRec>(size_t at) { return at == 0x4; }
    template <> inline bool IsString<EmotesRec>(size_t at) { return at == 0x4; }
    template <> inline bool IsString<ChrRacesRec>(size_t at) { return at == 0x18 || at == 0x2C || (at >= 0x38 && at <= 0x4C); }
}

namespace
{
    using namespace test;
    using namespace wxl_db2::gen;
    namespace tables = wxl_db2::tables;
    using tables::DisplayTable;

    /// Per table: Wow.exe's Load and LoadRecords (its vtable's fourth slot), the files.
    struct Spec
    {
        DisplayTable table;
        uintptr_t load;
        uintptr_t loadRecords;
        const char* dbc;
        const char* db2;
        const char* name;
    };

    constexpr Spec kSpecs[] = {
        {DisplayTable::CreatureDisplayInfo, 0x0063B450, 0x0065A810, "dbfilesclient\\creaturedisplayinfo.dbc",
         "dbfilesclient\\creaturedisplayinfo.db2", "CreatureDisplayInfo"},
        {DisplayTable::CreatureDisplayInfoExtra, 0x0063B200, 0x0065A6C0, "dbfilesclient\\creaturedisplayinfoextra.dbc",
         "dbfilesclient\\creaturedisplayinfoextra.db2", "CreatureDisplayInfoExtra"},
        {DisplayTable::CreatureModelData, 0x0063B8F0, 0x0065AA30, "dbfilesclient\\creaturemodeldata.dbc",
         "dbfilesclient\\creaturemodeldata.db2", "CreatureModelData"},
        {DisplayTable::GameObjectDisplayInfo, 0x0063FE70, 0x0065BE50, "dbfilesclient\\gameobjectdisplayinfo.dbc",
         "dbfilesclient\\gameobjectdisplayinfo.db2", "GameObjectDisplayInfo"},
        // Emotes' LoadRecords is folded: its vtable (0x00A27860) names 0x0065A4A0 in the fourth slot.
        {DisplayTable::Emotes, 0x0063E050, 0x0065A4A0, "dbfilesclient\\emotes.dbc", "dbfilesclient\\emotes.db2", "Emotes"},
    };

    template <class R>
    using T = test::Table<WowClientDB_Display<R>>;

    template <class Db>
    auto Rec(const Db& d, int32_t id) -> decltype(d.m_records)
    {
        return d.m_recordsById && id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
    }

    std::vector<uint8_t> ReadFile(const std::filesystem::path& p)
    {
        std::ifstream in(p, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    /// A file of `dir` by its name in any case ("" when absent).
    std::vector<uint8_t> FileIn(const char* dir, const std::string& name)
    {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (Lower(e.path().filename().string()) == name)
                return ReadFile(e.path());
        return {};
    }

    bool Is(const char* a, const char* b) { return a && b && std::string(a) == b; }
    bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

    struct Loaded
    {
        std::unique_ptr<T<CreatureDisplayInfoRec>> displays{new T<CreatureDisplayInfoRec>(kSpecs[0].loadRecords)};
        std::unique_ptr<T<CreatureDisplayInfoExtraRec>> extras{new T<CreatureDisplayInfoExtraRec>(kSpecs[1].loadRecords)};
        std::unique_ptr<T<CreatureModelDataRec>> models{new T<CreatureModelDataRec>(kSpecs[2].loadRecords)};
        std::unique_ptr<T<GameObjectDisplayInfoRec>> objects{new T<GameObjectDisplayInfoRec>(kSpecs[3].loadRecords)};
        std::unique_ptr<T<EmotesRec>> emotes{new T<EmotesRec>(kSpecs[4].loadRecords)};
    };

    template <class R>
    void Case(const Spec& s, const std::vector<uint8_t>& dbc, T<R>& joined)
    {
        std::unique_ptr<T<R>> wow(new T<R>(s.loadRecords)), alone(new T<R>(s.loadRecords));
        // The .dbc alone: hide the DB2 for the first two loads.
        auto db2 = files::g_files[s.db2];
        files::g_files.erase(s.db2);
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(s.load)(&wow->db, nullptr, "test", 1);
        tables::LoadDisplayTable(s.table, &alone->db, "test", 1);
        std::string why;
        Check(Same(*wow, *alone, DbcStrings(dbc), why) && wow->db.m_numRecords > 0,
              (std::string(s.name) + ": the .dbc alone loads as Wow.exe loads it " + why).c_str());
        files::g_files[s.db2] = db2;
        tables::LoadDisplayTable(s.table, &joined.db, "test", 1);
        const tables::Report& r = tables::DisplayTableReport(s.table);
        const bool kept = SameStock(*wow, joined, DbcStrings(dbc), why);
        Check(r.outcome == tables::Outcome::Loaded && r.stockRows == uint32_t(wow->db.m_numRecords) && r.addedRows > 0 && kept,
              (std::string(s.name) + ": beside the DB2 the .dbc's rows stay as Wow.exe loads them, the others added " + why).c_str());
        std::printf("     %s: %u rows of the .dbc (Wow.exe %d), %u added, %u retail rows of its ids left out, %u file ids unnamed%s%s\n",
                    s.name, r.stockRows, wow->db.m_numRecords, r.addedRows, r.shadowedRows, r.unnamed, r.why[0] ? "; " : "", r.why);
    }

    /// The ids past 32 of a chrraces.db2 and their PlayableRaceBit, by the declared table (the file's own layout).
    void PastRaces(const std::vector<uint8_t>& bytes, std::vector<int32_t>& ids, std::vector<int32_t>& bits)
    {
        static constexpr wxl_db2::Field kFields[] = {
            { "ClientPrefix" }, { "ClientFileString" }, { "Name_lang" }, { "Name_female_lang" },
            { "Name_lowercase_lang" }, { "Name_female_lowercase_lang" }, { "Lore_name_lang" },
            { "Lore_name_female_lang" }, { "Lore_name_lower_lang" }, { "Lore_name_lower_female_lang" },
            { "LoreDescription_lang" }, { "Short_name_lang" }, { "Short_name_female_lang" }, { "Short_name_lower_lang" },
            { "Short_name_lower_female_lang" }, { "Flags" }, { "FactionID" }, { "CinematicSequenceID" },
            { "ResSicknessSpellID" }, { "SplashSoundID" }, { "CreateScreenFileDataID" }, { "SelectScreenFileDataID" },
            { "LowResScreenFileDataID" }, { "AlteredFormStartVisualKitID", 3 }, { "AlteredFormFinishVisualKitID", 3 },
            { "HeritageArmorAchievementID" }, { "StartingLevel" }, { "UiDisplayOrder" }, { "PlayableRaceBit" },
            { "TransmogrifyDisabledSlotMask" }, { "AlteredFormCustomizeOffsetFallback", 3 },
            { "AlteredFormCustomizeRotationFallback" }, { "Field_9_1_0_38312_030", 3 }, { "Field_9_1_0_38312_031", 3 },
            { "BaseLanguage" }, { "CreatureType" }, { "Alliance" }, { "Race_related" }, { "UnalteredVisualRaceID" },
            { "DefaultClassID" }, { "NeutralRaceID" }, { "MaleModelFallbackRaceID" }, { "MaleModelFallbackSex" },
            { "FemaleModelFallbackRaceID" }, { "FemaleModelFallbackSex" }, { "MaleTextureFallbackRaceID" },
            { "MaleTextureFallbackSex" }, { "FemaleTextureFallbackRaceID" }, { "FemaleTextureFallbackSex" },
            { "HelmetAnimScalingRaceID" }, { "UnalteredVisualCustomizationRaceID" },
        };
        static constexpr wxl_db2::Definition kDefinition{"chrraces", "DBFilesClient\\chrraces.db2", 0x4F44C796u, kFields};
        wxl_db2::Table table;
        if (!table.LoadBytes(kDefinition, bytes.data(), bytes.size()))
            return;
        for (const wxl_db2::wdc5::Row& row : table.Rows())
            if (row.id > uint32_t(tables::kLastRace))
            {
                ids.push_back(int32_t(row.id));
                bits.push_back(int32_t(table.Value(row, "PlayableRaceBit")));
            }
    }

    /// CharBaseInfo joined beside `races` (ChrRaces with its retail races).
    void RaceClasses(T<ChrRacesRec>& races)
    {
        using Base = T<EmotesRec>;
        auto wow = std::make_unique<Base>(0x00659B80), joined = std::make_unique<Base>(0x00659B80);
        auto classes = std::make_unique<Base>(wxl::offsets::WowClientDB_ChrClassesRec::LoadRecords);
        const auto load = [](uintptr_t at, void* db) {
            reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(at)(db, nullptr, "test", 1);
        };
        load(0x00639840, &wow->db);
        load(0x00639840, &joined->db);
        load(0x0063A8A0, &classes->db);
        Check(wow->db.m_numRecords > 0 && classes->db.m_numRecords > 0, "CharBaseInfo and ChrClasses load as Wow.exe loads them");

        tables::JoinRaceClassTable(&joined->db, &races.db, &classes->db, "test", 1);
        const tables::RaceClassJoin& j = tables::RaceClassJoinResult();
        const auto* before = reinterpret_cast<const tables::CharBaseInfoRec*>(wow->db.m_records);
        const auto* after = reinterpret_cast<const tables::CharBaseInfoRec*>(joined->db.m_records);
        bool kept = joined->db.m_numRecords == wow->db.m_numRecords + int32_t(j.added);
        for (int32_t i = 0; kept && i < wow->db.m_numRecords; ++i)
            kept = before[i].m_raceID == after[i].m_raceID && before[i].m_classID == after[i].m_classID &&
                   before[i].m_generatedID == after[i].m_generatedID;
        Check(kept, "CharBaseInfo: the .dbc's rows stay as Wow.exe loads them, the retail ones after them");

        // Each added row: a race ChrRaces holds and the .dbc gives no class, a class ChrClasses holds, its id its
        // row's number, found by that id.
        bool right = j.added > 0;
        std::string goblin, mechagnome, kulTiran;
        for (int32_t i = wow->db.m_numRecords; i < joined->db.m_numRecords; ++i)
        {
            const tables::CharBaseInfoRec& r = after[i];
            bool stock = false;
            for (int32_t k = 0; k < wow->db.m_numRecords; ++k)
                stock = stock || before[k].m_raceID == r.m_raceID;
            right = right && !stock && Rec(races.db, r.m_raceID) && Rec(classes->db, r.m_classID) && r.m_generatedID == i &&
                    reinterpret_cast<const void*>(Rec(joined->db, i)) == &r;
            std::string& list = r.m_raceID == 9 ? goblin : r.m_raceID == 37 ? mechagnome : kulTiran;
            if (r.m_raceID == 9 || r.m_raceID == 37 || r.m_raceID == 32)
                list += (list.empty() ? "" : " ") + std::to_string(r.m_classID);
        }
        std::printf("     CharBaseInfo: %d rows of the .dbc, %u added for %u race(s), %u of a class ChrClasses lacks left out, "
                    "%u retail race(s) the .dbc holds kept; 9: %s; 37: %s; 32: %s\n", wow->db.m_numRecords, j.added, j.races,
                    j.unknownClass, j.heldRaces, goblin.c_str(), mechagnome.c_str(), kulTiran.c_str());
        Check(right, "CharBaseInfo: each added row is of a race ChrRaces holds and the .dbc has no row for, and of a class "
                     "ChrClasses holds; its id is its row's number");
        Check(goblin == "1 3 4 5 6 7 8 9", "CharBaseInfo: the goblin's retail classes the client knows: 1 3 4 5 6 7 8 9");
        if (Rec(races.db, 37))
            Check(mechagnome == "1 3 4 5 6 8 9", "CharBaseInfo: the mechagnome's retail classes the client knows: 1 3 4 5 6 8 9");
        Check(j.unknownClass > 0, "CharBaseInfo: the retail rows of a class ChrClasses lacks (10, 14, 15) are left out");

        // Off: the client's own table.
        auto off = std::make_unique<Base>(0x00659B80);
        load(0x00639840, &off->db);
        tables::SetRetailRaceClasses(false);
        tables::JoinRaceClassTable(&off->db, &races.db, &classes->db, "test", 1);
        tables::SetRetailRaceClasses(true);
        Check(off->db.m_numRecords == wow->db.m_numRecords, "CharBaseInfo: with RetailRaceClasses off the table is the client's own");
    }

    void Tables(const char* dbcDir, const char* db2Dir)
    {
        files::g_files.clear();
        // The export's tables (names, materials, the five) and the client's .dbc files.
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(db2Dir, ec))
            files::g_files["dbfilesclient\\" + Lower(e.path().filename().string())] = ReadFile(e.path());
        std::vector<uint8_t> dbcs[5];
        for (int i = 0; i < 5; ++i)
        {
            dbcs[i] = FileIn(dbcDir, std::filesystem::path(kSpecs[i].dbc).filename().string());
            files::g_files[kSpecs[i].dbc] = dbcs[i];
        }
        files::g_files["dbfilesclient\\chrraces.dbc"] = FileIn(dbcDir, "chrraces.dbc");

        Loaded l;
        Case(kSpecs[0], dbcs[0], *l.displays);
        Case(kSpecs[1], dbcs[1], *l.extras);
        Case(kSpecs[2], dbcs[2], *l.models);
        Case(kSpecs[3], dbcs[3], *l.objects);
        Case(kSpecs[4], dbcs[4], *l.emotes);

        // Firefly (114621): model 14233, scale 0.33, two skins in the model's folder.
        const CreatureDisplayInfoRec* fly = Rec(l.displays->db, 114621);
        Check(fly && fly->m_modelID == 14233 && Near(fly->m_creatureModelScale, 0.33f) && fly->m_creatureModelAlpha == 255 &&
                  Is(fly->m_textureVariation[0], "firefly2_green") && Is(fly->m_textureVariation[1], "firefly2_glow_green") &&
                  Is(fly->m_textureVariation[2], "") && Is(fly->m_portraitTextureName, "") && fly->m_extendedDisplayInfoID == 0,
              "CreatureDisplayInfo: 114621 added, model 14233, scale 0.33, skins firefly2_green / firefly2_glow_green");
        const CreatureDisplayInfoRec* shredder = Rec(l.displays->db, 122881);
        Check(shredder && Is(shredder->m_textureVariation[0], "goblinshreddermech_red_1") &&
                  Is(shredder->m_textureVariation[2], "goblinshreddermech_red_2"),
              "CreatureDisplayInfo: 122881's first three skins (the retail fourth has no field)");
        Check(Rec(l.displays->db, 11686) == l.displays->db.m_records + (Rec(l.displays->db, 11686) - l.displays->db.m_records) &&
                  Rec(l.displays->db, 11686) - l.displays->db.m_records < int32_t(tables::DisplayTableReport(DisplayTable::CreatureDisplayInfo).stockRows),
              "CreatureDisplayInfo: 11686, in the .dbc, is the client's own row");
        const CreatureModelDataRec* model = Rec(l.models->db, 14233);
        Check(model && Is(model->m_modelName, "creature\\firefly2\\firefly2.m2") && Near(model->m_geoBox[0], -1.534f) &&
                  model->m_soundID == 0 && model->m_bloodID == 0,
              "CreatureModelData: 14233 added, its model's path and box, the retail sound and blood ids left at 0");
        const CreatureDisplayInfoExtraRec* goblin = Rec(l.extras->db, 156939);
        Check(goblin && goblin->m_displayRaceID == 9 && goblin->m_displaySexID == 0 &&
                  Is(goblin->m_bakeName, "creaturedisplayextra-156939.blp"),
              "CreatureDisplayInfoExtra: 156939 goblin male, its baked texture under Textures\\BakedNpcTextures\\");
        const CreatureDisplayInfoExtraRec* human = Rec(l.extras->db, 157680);
        Check(human && human->m_displayRaceID == 1 && Is(human->m_bakeName, "creaturedisplayextra-157680_hd.blp"),
              "CreatureDisplayInfoExtra: 157680 human, the HD baked texture (its base one is 0)");
        const GameObjectDisplayInfoRec* door = Rec(l.objects->db, 100102);
        Check(door && Is(door->m_modelName, "world\\expansion10\\doodads\\goblin\\11go_goblin_gratedoor01.m2"),
              "GameObjectDisplayInfo: 100102 added, its model's path");
        const EmotesRec* guard = Rec(l.emotes->db, 714);
        const EmotesRec* hammer = Rec(l.emotes->db, 1043);
        Check(guard && guard->m_animID == 1240 && Is(guard->m_emoteSlashCommand, "STATE_WAGUARDSTAND01") &&
                  guard->m_emoteSpecProc == 2 && hammer && hammer->m_animID == 136 && hammer->m_eventSoundID == 1143,
              "Emotes: 714 (animation 1240) and 1043 (animation 136, sound kit 1143) added as retail numbers them");

        // ChrRaces as Wow.exe loads it (Load 0x0063AB00, the second slot of its vtable 0x00A274C8; LoadRecords the
        // fourth), then the check the loads run once the three tables are in.
        auto races = std::make_unique<T<EmotesRec>>(wxl::offsets::WowClientDB_ChrRacesRec::LoadRecords);
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(0x0063AB00)(&races->db, nullptr, "test", 1);
        const int32_t addedDisplays = int32_t(tables::DisplayTableReport(DisplayTable::CreatureDisplayInfo).stockRows);
        const int32_t addedExtras = int32_t(tables::DisplayTableReport(DisplayTable::CreatureDisplayInfoExtra).stockRows);
        const tables::DisplayCheck c = tables::KeepDisplaysUsable(l.displays->db, addedDisplays, l.extras->db, addedExtras,
                                                                  l.models->db, races->db,
                                                                  reinterpret_cast<void* const*>(races->db.m_recordsById));
        std::printf("     displays: %u extra rows hidden, %u displays hidden, %u displays without their extra row (ChrRaces up to %d)\n",
                    c.extrasHidden, c.displaysHidden, c.extrasCleared, races->db.m_maxID);
        const CreatureDisplayInfoRec* kulTiran = Rec(l.displays->db, 122754);
        Check(!Rec(l.extras->db, 157981) && kulTiran && kulTiran->m_extendedDisplayInfoID == 0 && Rec(l.extras->db, 156939) &&
                  c.displaysHidden == 0 && c.extrasHidden >= 2,
              "check: the Kul Tiran extra rows (race 32, past ChrRaces) leave the index, their displays show without one, "
              "the goblins stay");

        // ChrRaces through the native load, when the folder holds a retail chrraces.db2: the .dbc's rows as Wow.exe
        // loads them, then each retail race it lacks, a 3.3.5 row no player takes (its displays by ChrRaceXChrModel
        // and ChrModel when the folder holds them); past 32 only with a bit of a 32-bit mask, and none with
        // RetailRacesPast32 off. The Kul Tiran extra rows of a fresh load then stay.
        if (!FileIn(db2Dir, "chrraces.db2").empty())
        {
            std::string why;
            auto joined = std::make_unique<T<ChrRacesRec>>(wxl::offsets::WowClientDB_ChrRacesRec::LoadRecords);
            auto wow = std::make_unique<T<ChrRacesRec>>(wxl::offsets::WowClientDB_ChrRacesRec::LoadRecords);
            reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(0x0063AB00)(&wow->db, nullptr, "test", 1);
            wxl_db2::native::WowClientDB_Common_ChrRacesRec_Load(reinterpret_cast<WowClientDB_Base*>(&joined->db), nullptr, "test", 1);
            const tables::Report& r = tables::RaceTableReport();
            const bool kept = SameStock(*wow, *joined, DbcStrings(FileIn(dbcDir, "chrraces.dbc")), why);
            const ChrRacesRec* kt = Rec(joined->db, 32);
            std::printf("     ChrRaces: %u rows of the .dbc (Wow.exe %d), %u added, up to %d; 32: %s %s, displays %d / %d, "
                        "language %d, faction %d\n", r.stockRows, wow->db.m_numRecords, r.addedRows, joined->db.m_maxID,
                        kt ? kt->m_clientPrefix : "-", kt ? kt->m_clientFileString : "-", kt ? kt->m_maleDisplayID : 0,
                        kt ? kt->m_femaleDisplayID : 0, kt ? kt->m_baseLanguage : 0, kt ? kt->m_factionID : 0);
            Check(kept && r.stockRows == uint32_t(wow->db.m_numRecords), ("ChrRaces: the .dbc's rows stay as Wow.exe loads them " + why).c_str());
            Check(kt && Is(kt->m_clientPrefix, "Kt") && Is(kt->m_clientFileString, "KulTiran") && Is(kt->m_name, "Kul Tiran") &&
                      kt->m_baseLanguage == 7 && kt->m_creatureType == 7 && kt->m_resSicknessSpellID == 15007 &&
                      kt->m_splashSoundID == 1096 && kt->m_alliance == 0 && Is(kt->m_facialHairCustomization[1], "PIERCINGS"),
                  "ChrRaces: race 32 added from the retail row (prefix Kt, KulTiran, language 7, creature type 7)");
            Check(kt && kt->m_flags == 13, "ChrRaces: an added race is one no player takes (flags 12 and 0x1)");
            // Past 32: the races the retail rows give a bit of a 32-bit mask, as the file names them.
            uint32_t past = 0, pastAdded = 0;
            bool pastRight = true;
            {
                const std::vector<uint8_t> bytes = FileIn(db2Dir, "chrraces.db2");
                std::vector<int32_t> ids, bits;
                PastRaces(bytes, ids, bits);
                for (size_t i = 0; i < ids.size(); ++i)
                {
                    ++past;
                    const ChrRacesRec* rec = Rec(joined->db, ids[i]);
                    const bool masked = bits[i] >= 0 && bits[i] <= 31 && ids[i] <= tables::kLastRaceByte;
                    pastAdded += rec != nullptr;
                    pastRight = pastRight && (rec != nullptr) == masked && (!rec || rec->m_flags == 13);
                }
            }
            std::printf("     ChrRaces: %u retail race(s) past 32, %u added by their PlayableRaceBit\n", past, pastAdded);
            Check(pastRight, "ChrRaces: a race past 32 is added exactly when its PlayableRaceBit is a bit of a 32-bit mask");
            if (const ChrRacesRec* mg = Rec(joined->db, 37))
            {
                std::printf("     ChrRaces: 37: %s %s, displays %d / %d, language %d, faction %d, flags %d\n", mg->m_clientPrefix,
                            mg->m_clientFileString, mg->m_maleDisplayID, mg->m_femaleDisplayID, mg->m_baseLanguage,
                            mg->m_factionID, mg->m_flags);
                Check(Is(mg->m_clientPrefix, "Mg") && Is(mg->m_clientFileString, "Mechagnome") && mg->m_factionID == 115 &&
                          mg->m_baseLanguage == 7 && mg->m_alliance == 0 && mg->m_maleDisplayID == 90786 &&
                          mg->m_femaleDisplayID == 90787 && mg->m_flags == 13,
                      "ChrRaces: race 37 added from the retail row (Mg, Mechagnome, faction 115, displays 90786 / 90787), "
                      "a race no player takes");
            }
            {
                // RetailRacesPast32 off: none past 32, the others as before.
                auto low = std::make_unique<T<ChrRacesRec>>(wxl::offsets::WowClientDB_ChrRacesRec::LoadRecords);
                tables::SetRetailRaces(true, false);
                wxl_db2::native::WowClientDB_Common_ChrRacesRec_Load(reinterpret_cast<WowClientDB_Base*>(&low->db), nullptr, "test", 1);
                tables::SetRetailRaces(true, true);
                Check(low->db.m_maxID <= tables::kLastRace && !Rec(low->db, 37) && Rec(low->db, 32),
                      "ChrRaces: with RetailRacesPast32 off no race past 32 is added, the Kul Tirans' 32 still is");
            }

            // CharBaseInfo beside the joined races (Load 0x00639840, LoadRecords 0x00659B80; ChrClasses' Load
            // 0x0063A8A0): the .dbc's rows as Wow.exe loads them, then the retail classes of the races it has no row
            // for, less the classes ChrClasses lacks.
            files::g_files["dbfilesclient\\charbaseinfo.dbc"] = FileIn(dbcDir, "charbaseinfo.dbc");
            files::g_files["dbfilesclient\\chrclasses.dbc"] = FileIn(dbcDir, "chrclasses.dbc");
            if (!FileIn(db2Dir, "charbaseinfo.db2").empty() && !FileIn(dbcDir, "charbaseinfo.dbc").empty() &&
                !FileIn(dbcDir, "chrclasses.dbc").empty())
                RaceClasses(*joined);

            // A fresh check against the joined races: the Kul Tiran extra rows stay.
            Loaded again;
            Case(kSpecs[0], dbcs[0], *again.displays);
            Case(kSpecs[1], dbcs[1], *again.extras);
            Case(kSpecs[2], dbcs[2], *again.models);
            const tables::DisplayCheck j = tables::KeepDisplaysUsable(
                again.displays->db, int32_t(tables::DisplayTableReport(DisplayTable::CreatureDisplayInfo).stockRows), again.extras->db,
                int32_t(tables::DisplayTableReport(DisplayTable::CreatureDisplayInfoExtra).stockRows), again.models->db, joined->db,
                reinterpret_cast<void* const*>(joined->db.m_recordsById));
            const CreatureDisplayInfoRec* ktDisplay = Rec(again.displays->db, 122754);
            Check(Rec(again.extras->db, 157981) && ktDisplay && ktDisplay->m_extendedDisplayInfoID != 0 && j.extrasHidden + 2 <= c.extrasHidden,
                  "check: with race 32 joined, the Kul Tiran extra rows stay and their displays keep them");
        }

        // RetailDisplayOverrides on: retail rows in CreatureDisplayInfo.db2 and CreatureModelData.db2 replace stock
        // rows of the same ids while preserving untranslated stock fields (e.g. SoundID).
        {
            tables::SetRetailDisplayOverrides(true);
            auto overDisplays = std::make_unique<T<CreatureDisplayInfoRec>>(kSpecs[0].loadRecords);
            auto overModels = std::make_unique<T<CreatureModelDataRec>>(kSpecs[2].loadRecords);
            tables::LoadDisplayTable(DisplayTable::CreatureDisplayInfo, &overDisplays->db, "test", 1);
            tables::LoadDisplayTable(DisplayTable::CreatureModelData, &overModels->db, "test", 1);
            tables::SetRetailDisplayOverrides(false);
            const tables::Report& rd = tables::DisplayTableReport(DisplayTable::CreatureDisplayInfo);
            const tables::Report& rm = tables::DisplayTableReport(DisplayTable::CreatureModelData);
            Check(rd.outcome == tables::Outcome::Loaded && rd.replacedRows > 0 && rd.shadowedRows == 0,
                  "RetailDisplayOverrides: CreatureDisplayInfo replaces colliding stock rows");
            Check(rm.outcome == tables::Outcome::Loaded && rm.replacedRows > 0 && rm.shadowedRows == 0,
                  "RetailDisplayOverrides: CreatureModelData replaces colliding stock rows");
            std::printf("     RetailDisplayOverrides: CDI %u kept (%u replaced), %u retail; CMD %u kept (%u replaced), %u retail\n",
                        rd.stockRows, rd.replacedRows, rd.addedRows, rm.stockRows, rm.replacedRows, rm.addedRows);
            // If chicken 111 / 304 is present in this export, verify both the retail model/skin and preserved sound id.
            if (const CreatureModelDataRec* m111 = Rec(overModels->db, 111))
            {
                if (Is(m111->m_modelName, "creature\\chicken2\\chicken2.m2"))
                    Check(m111->m_soundID == 111,
                          "RetailDisplayOverrides: model 111 uses creature\\chicken2\\chicken2.m2 and preserves stock SoundID 111");
            }
            if (const CreatureDisplayInfoRec* d304 = Rec(overDisplays->db, 304))
            {
                if (Is(d304->m_textureVariation[0], "chicken2_white"))
                    Check(d304->m_modelID == 111,
                          "RetailDisplayOverrides: display 304 uses model 111 and retail skin chicken2_white");
            }
        }
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dbcDir = std::getenv("WXL_DB2_DISPLAY_DBC");
    const char* db2Dir = std::getenv("WXL_DB2_DISPLAY_DIR");
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    if (!dbcDir || !*dbcDir || !db2Dir || !*db2Dir || FileIn(dbcDir, "creaturedisplayinfo.dbc").empty() ||
        FileIn(db2Dir, "creaturedisplayinfo.db2").empty())
    {
        std::printf("skipped: set WXL_DB2_DISPLAY_DBC (the client's .dbc files) and WXL_DB2_DISPLAY_DIR (an export's "
                    "dbfilesclient folder)\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    Tables(dbcDir, db2Dir);
    return wxl::stock::Result();
}
