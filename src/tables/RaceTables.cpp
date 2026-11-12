// SPDX-License-Identifier: GPL-3.0-or-later
// ChrRaces joined to the retail chrraces.db2: a 3.3.5 row made for each retail race the client lacks, of 32 or less,
// or past 32 with a bit of a 32-bit race mask (PlayableRaceBit); each added row a race no player takes (flag 0x1).

#include "tables/RaceTables.hpp"

#include "tables/RaceRecords.hpp"

#include "table/Db2Table.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        using gen::ChrRacesRec;

        // chrraces.db2 12.1.7 (WoWDBDefs ChrRaces.dbd, layout 4F44C796): every physical field in file order, the id
        // not inline.
        constexpr Field kChrRacesFields[] = {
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
        constexpr Definition kChrRaces{
            "chrraces", "DBFilesClient\\chrraces.db2", 0x4F44C796u, kChrRacesFields,
        };

        // A race's display per sex: ChrRaceXChrModel -> ChrModel.DisplayID (retail ChrRaces holds none). The same
        // declarations as the appearance tables' (schemas/appearance/AppearanceTables.cpp).
        constexpr Field kChrRaceXChrModelFields[] = {
            { "ChrRacesID" }, { "ChrModelID" }, { "Sex" }, { "AllowedTransmogSlots" },
        };
        constexpr Definition kChrRaceXChrModel{
            "chrracexchrmodel", "DBFilesClient\\chrracexchrmodel.db2", 0xA203BC29u, kChrRaceXChrModelFields,
        };
        constexpr Field kChrModelFields[] = {
            { "FaceCustomizationOffset", 3 }, { "CustomizeOffset", 3 }, { "ID" }, { "Sex" },
            { "DisplayID" }, { "CharComponentTextureLayoutID" }, { "Flags" },
            { "SkeletonFileDataID" }, { "ModelFallbackChrModelID" }, { "TextureFallbackChrModelID" },
            { "HelmVisFallbackChrModelID" }, { "CustomizeScale" }, { "CustomizeFacing" },
            { "CameraDistanceOffset" }, { "BarberShopCameraOffsetScale" },
            { "BarberShopCameraRotationFacing" }, { "BarberShopCameraRotationOffset" },
        };
        constexpr Definition kChrModel{
            "chrmodel", "DBFilesClient\\chrmodel.db2", 0x03FAB755u, kChrModelFields,
        };

        // The columns a 3.3.5 row has and the retail table does not. DEVINÉ each: no retail source.
        constexpr int32_t kFlags = 12;              // ChrRaces.m_flags: retail Flags' bits mean other things
        // ChrRaces.m_flags bit 0, a race no player takes: the creation screen lists the rows without it whose faction
        // template is the Alliance's or the Horde's (CCharacterCreation::Initialize 0x004E1C20, `test byte [row+4], 1` at
        // 0x004E1C9D), the item tooltips and the equip test name them (0x0062AC5F, 0x0062ADD3, 0x0062AE82; 0x005E9320,
        // 0x005E93EC, 0x005E948C); nothing else reads it. The client's own rows of the races it never offers hold it
        // (Goblin 0x1, FelOrc 0x5). An added row holds it too: a retail race whose FactionID the client knows (the Kul
        // Tirans' 1, the Mechagnomes' 115) would otherwise be listed on a creation screen that has no button for it.
        constexpr int32_t kNotPlayable = 1;
        constexpr int32_t kExplorationSound = 4140; // the Alliance races' exploration sound
        constexpr const char* kFacialHair[2] = {"NORMAL", "PIERCINGS"};
        constexpr const char* kHair = "NORMAL";

        // The texts each row holds; the id first.
        constexpr Bound kTexts[] = {
            { 0, Kind::Id, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_clientPrefix), Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_clientFileString), Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_name), Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_nameFemale), Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_nameMale), Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_facialHairCustomization), Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_facialHairCustomization) + 4, Kind::String, 0, 0, Cast::Copy },
            { offsetof(ChrRacesRec, m_hairCustomization), Kind::String, 0, 0, Cast::Copy },
        };
        const TableBinding kBinding = {
            "ChrRaces", "DBFilesClient\\chrraces.db2", 0x4F44C796u, sizeof(ChrRacesRec), {}, kTexts, {}, {}, 0, false,
        };

        Report g_report;
        bool g_on = true;
        bool g_past32 = true;
        LogFn g_log = nullptr;

        void Log(bool warning, const char* text)
        {
            if (g_log)
                g_log(warning, text);
        }

        ClientTable View(void* db)
        {
            auto* d = static_cast<gen::WowClientDB_Display<ChrRacesRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        bool Holds(const gen::WowClientDB_Display<ChrRacesRec>& d, int32_t id)
        {
            return d.m_loaded && d.m_recordsById && id >= d.m_minID && id <= d.m_maxID && d.m_recordsById[id - d.m_minID];
        }

        /// The DisplayID of a race and sex's ChrModel, 0 when the set pairs none.
        uint32_t DisplayOf(const Table& raceModel, const Table& chrModel, uint32_t race, uint32_t sex)
        {
            for (const wdc5::Row& row : raceModel.Rows())
                if (raceModel.Value(row, "ChrRacesID") == race && raceModel.Value(row, "Sex") == sex)
                    if (const wdc5::Row* model = chrModel.Find(raceModel.Value(row, "ChrModelID")))
                        return chrModel.Value(*model, "DisplayID");
            return 0;
        }

        /// A text of the retail row, "" when it has none (the client reads every text field).
        const char* Text(const Table& t, const wdc5::Row& row, const char* field)
        {
            const char* s = t.String(row, field);
            return s ? s : "";
        }
    }

    void SetRetailRaces(bool on, bool past32)
    {
        g_on = on;
        g_past32 = past32;
    }

    void SetRaceLog(LogFn log) { g_log = log; }

    const Report& RaceTableReport() { return g_report; }

    void JoinRaceTable(void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        if (!g_on)
        {
            Log(false, "races: retail races off (RetailRaces): the client's own ChrRaces");
            return;
        }
        Table races;
        std::string error;
        if (!races.Load(kChrRaces, &error))
        {
            char text[320];
            std::snprintf(text, sizeof text, "races: no retail chrraces.db2 (%s): the client's own ChrRaces", error.c_str());
            Log(false, text);
            return;
        }
        Table raceModel, chrModel;
        std::string modelError;
        const bool models = raceModel.Load(kChrRaceXChrModel, &modelError) && chrModel.Load(kChrModel, &modelError);

        const auto& d = *static_cast<const gen::WowClientDB_Display<ChrRacesRec>*>(db);
        std::vector<ChrRacesRec> rows;
        std::string added, past, bits;
        uint32_t held = 0;
        for (const wdc5::Row& row : races.Rows())
        {
            const int32_t id = static_cast<int32_t>(row.id);
            if (Holds(d, id))
            {
                ++held;
                continue;
            }
            // Past 32 the client's `1 << (race - 1)` folds onto a low race's bit: only a race the retail row gives a bit
            // of a 32-bit mask (PlayableRaceBit 0 to 31) is added, for a client whose masks read that bit.
            const int32_t bit = static_cast<int32_t>(races.Value(row, "PlayableRaceBit"));
            const bool masked = bit >= 0 && bit <= 31;
            if (id < 1 || id > kLastRaceByte || (id > kLastRace && !(g_past32 && masked)))
            {
                past += (past.empty() ? "" : " ") + std::to_string(id);
                continue;
            }
            if (id > kLastRace)
                bits += (bits.empty() ? "" : ", ") + std::to_string(id) + " bit " + std::to_string(bit);
            ChrRacesRec r{};
            r.m_id = id;
            r.m_flags = kFlags | kNotPlayable;
            r.m_factionID = static_cast<int32_t>(races.Value(row, "FactionID"));
            r.m_explorationSoundID = kExplorationSound;
            r.m_maleDisplayID = models ? static_cast<int32_t>(DisplayOf(raceModel, chrModel, row.id, 0)) : 0;
            r.m_femaleDisplayID = models ? static_cast<int32_t>(DisplayOf(raceModel, chrModel, row.id, 1)) : 0;
            r.m_clientPrefix = Text(races, row, "ClientPrefix");
            r.m_baseLanguage = static_cast<int8_t>(races.Value(row, "BaseLanguage"));
            r.m_creatureType = static_cast<int32_t>(races.Value(row, "CreatureType") & 0xFF);
            r.m_resSicknessSpellID = static_cast<int32_t>(races.Value(row, "ResSicknessSpellID"));
            r.m_splashSoundID = static_cast<int32_t>(races.Value(row, "SplashSoundID"));
            r.m_clientFileString = Text(races, row, "ClientFileString");
            r.m_cinematicSequenceID = static_cast<int32_t>(races.Value(row, "CinematicSequenceID"));
            r.m_alliance = static_cast<int8_t>(races.Value(row, "Alliance"));
            // The archive's language's names (the retail file is of one locale); a race of no female name takes its
            // own, as the male name does (DEVINÉ: the 3.3.5 rows name both).
            r.m_name = Text(races, row, "Name_lang");
            r.m_nameFemale = *Text(races, row, "Name_female_lang") ? Text(races, row, "Name_female_lang") : r.m_name;
            r.m_nameMale = r.m_name;
            r.m_facialHairCustomization[0] = kFacialHair[0];
            r.m_facialHairCustomization[1] = kFacialHair[1];
            r.m_hairCustomization = kHair;
            r.m_requiredExpansion = 0;
            rows.push_back(r);
            char one[200];
            std::snprintf(one, sizeof one, "%s%d %s (displays %d / %d)", added.empty() ? "" : ", ", id, r.m_clientFileString,
                          r.m_maleDisplayID, r.m_femaleDisplayID);
            added += one;
        }

        if (!rows.empty())
        {
            auto* p = static_cast<uint8_t*>(wxl::game::Native<off::SMemAllocFn>(off::SMemAlloc)(sizeof(ChrRacesRec) * rows.size(),
                                                                                              file, line, 0));
            if (!p)
            {
                Log(true, "races: no memory for the retail rows: the client's own ChrRaces");
                return;
            }
            std::memcpy(p, rows.data(), sizeof(ChrRacesRec) * rows.size());
            // The texts point into `races` and the statics above: valid for the call, copied into the table's block.
            JoinRows(kBinding, View(db), stringBytes, p, static_cast<uint32_t>(rows.size()), file, line, g_report);
        }

        char text[1400];
        std::snprintf(text, sizeof text, "races: %zu retail race(s) added to ChrRaces%s%s; %u the client holds kept as it loads them%s%s%s%s%s; "
                      "each added row a race no player takes (flag 0x1: never on the creation screen until something lifts "
                      "it); of an added row: flags %d, exploration sound %d, facial hair \"%s\" / \"%s\", hair \"%s\", the "
                      "female and male names the neutral one when the file has none: DEVINÉ (RetailRaces%s)",
                      rows.size(), added.empty() ? "" : ": ", added.c_str(), held,
                      bits.empty() ? "" : "; past 32, added by their PlayableRaceBit: ", bits.c_str(),
                      past.empty() ? "" : (g_past32 ? "; past 32 without a bit of a 32-bit mask, never added: "
                                                    : "; past 32, never added (RetailRacesPast32 off): "),
                      past.c_str(), models ? "" : ("; no display by ChrRaceXChrModel (" + modelError + ")").c_str(),
                      kFlags | kNotPlayable, kExplorationSound, kFacialHair[0], kFacialHair[1], kHair,
                      g_past32 ? ", RetailRacesPast32" : "");
        Log(false, text);
    }
}
