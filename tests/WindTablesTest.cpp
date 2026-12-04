// SPDX-License-Identifier: GPL-3.0-or-later
// The retail wind's tables as another extension declared them (wxl-modern-m2, src/wind/Tables.cpp: the same names, files,
// layout hashes and fields, copied here: wxl.db2 reads catalogue tables only, these are for the catalogue to take in), read from real 12.1.7 files: WindSettings.db2, Weather.db2,
// AreaTable.db2, BoneWindModifiers.db2, BoneWindModifierModel.db2. Each decodes under its layout, and holds the rows the
// wind looks up: the weather's row, the area's and its parents', the default row 1.
//
// WXL_DB2_WIND_DIR: a folder holding the files, flat (the 12.1.7 reference folder) or under DBFilesClient\ (a deployment's
// db patch); skipped without it. No .dbc is involved: the client's own AreaTable.dbc and Weather.dbc are other files.

#include "table/Db2Table.hpp"

#include "Check.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace fs = std::filesystem;

    // The physical fields in file order, as wxl-modern-m2 declares them (12.1.7; db2.py info).
    constexpr Field kWindSettings[] = { { "BaseDir", 3 }, { "VarianceDir", 3 }, { "MaxStepDir", 3 }, { "BaseMag" },
                                        { "VarianceMagOver" }, { "VarianceMagUnder" }, { "MaxStepMag" }, { "Frequency" },
                                        { "Duration" }, { "Flags" } };
    constexpr Field kWeather[] = { { "Type" }, { "Field_9_0_1_33978_001" }, { "TransitionSkyBox" }, { "AmbienceID" },
                                   { "SoundAmbienceID" }, { "EffectType" }, { "EffectTextureFileDataID" }, { "WindSettingsID" },
                                   { "Scale" }, { "Volatility" }, { "TwinkleIntensity" }, { "FallModifier" },
                                   { "RotationalSpeed" }, { "ParticulateFileDataID" }, { "VolumeEdgeFadeStart" },
                                   { "OverrideColor" }, { "OverrideColorIntensity" }, { "OverrideCount" }, { "OverrideOpacity" },
                                   { "VolumeFlags" }, { "LightningID" }, { "Intensity", 2 }, { "EffectColor", 3 } };
    constexpr Field kArea[] = { { "ZoneName" }, { "AreaName_lang" }, { "ContinentID" }, { "ParentAreaID" }, { "AreaBit" },
                                { "SoundProviderPref" }, { "SoundProviderPrefUnderwater" }, { "AmbienceID" }, { "UwAmbience" },
                                { "ZoneMusic" }, { "UwZoneMusic" }, { "ExplorationLevel" }, { "IntroSound" }, { "UwIntroSound" },
                                { "FactionGroupMask" }, { "Ambient_multiplier" }, { "MountFlags" }, { "PvpCombatWorldStateID" },
                                { "WildBattlePetLevelMin" }, { "WildBattlePetLevelMax" }, { "WindSettingsID" }, { "ContentTuningID" },
                                { "Flags", 2 }, { "LiquidTypeID", 4 } };
    constexpr Field kModifiers[] = { { "Multiplier", 3 }, { "PhaseMultiplier" } };
    constexpr Field kModifierModels[] = { { "FileDataID" }, { "BoneWindModifierID" } };

    constexpr Definition kWindSettingsDef{ "WindSettings", "WindSettings.db2", 0xCF880AC0u, kWindSettings };
    constexpr Definition kWeatherDef{ "Weather", "Weather.db2", 0x1628B83Cu, kWeather };
    constexpr Definition kAreaDef{ "AreaTable", "AreaTable.db2", 0x9995B797u, kArea };
    constexpr Definition kModifiersDef{ "BoneWindModifiers", "BoneWindModifiers.db2", 0x2CD1770Eu, kModifiers };
    constexpr Definition kModifierModelsDef{ "BoneWindModifierModel", "BoneWindModifierModel.db2", 0xF84A16EFu, kModifierModels };

    float F(uint32_t bits)
    {
        float f;
        std::memcpy(&f, &bits, sizeof f);
        return f;
    }

    bool ReadFile(const fs::path& folder, std::string_view name, std::vector<uint8_t>& bytes)
    {
        for (const fs::path& p : { folder / name, folder / "DBFilesClient" / name, folder / "dbfilesclient" / name })
        {
            std::ifstream in(p, std::ios::binary);
            if (!in) continue;
            bytes.assign(std::istreambuf_iterator<char>(in), {});
            return !bytes.empty();
        }
        return false;
    }

    bool Load(const fs::path& folder, const Definition& d, Table& t)
    {
        std::vector<uint8_t> bytes;
        std::string error;
        const bool read = ReadFile(folder, d.filename, bytes);
        const bool ok = read && t.LoadBytes(d, bytes.data(), bytes.size(), &error);
        std::printf("     %.*s: %s, %zu rows%s%s\n", int(d.filename.size()), d.filename.data(),
                    !read ? "not found" : ok ? "decoded" : "refused", ok ? t.Rows().size() : size_t(0), error.empty() ? "" : ": ",
                    error.c_str());
        Check(ok, (std::string(d.filename) + " decodes under the wind's declaration (layout and fields)").c_str());
        return ok;
    }
}

int main()
{
    const char* dir = std::getenv("WXL_DB2_WIND_DIR");
    if (!dir || !*dir)
    {
        std::printf("WXL_DB2_WIND_DIR not set: skipped\n");
        return 77;
    }
    const fs::path folder(dir);

    Table settings, weather, area, modifiers, models;
    if (Load(folder, kWindSettingsDef, settings))
    {
        Check(settings.Rows().size() == 16, "WindSettings: 16 rows (12.1.7)");
        const wdc5::Row* one = settings.Find(1);
        Check(one && F(settings.Value(*one, "BaseDir", 1)) == 1.0f && F(settings.Value(*one, "BaseMag")) == 5.0f &&
                  F(settings.Value(*one, "VarianceMagOver")) == 6.0f && F(settings.Value(*one, "VarianceMagUnder")) == 5.0f &&
                  F(settings.Value(*one, "MaxStepMag")) == 1.0f,
              "WindSettings 1 (the default row): BaseDir 0 1 0, BaseMag 5, over 6, under 5, step 1 (the built-in breeze's numbers)");
        const wdc5::Row* r136 = settings.Find(136);
        Check(r136 && F(settings.Value(*r136, "BaseDir", 0)) == 10.0f && F(settings.Value(*r136, "VarianceDir", 2)) == 0.5f &&
                  F(settings.Value(*r136, "BaseMag")) == 2.0f,
              "WindSettings 136: BaseDir 10 10 0, VarianceDir z 0.5, BaseMag 2");
        Check(settings.Find(13) && settings.Find(11) && settings.Find(12), "WindSettings 11, 12 and 13 (the areas' and weathers' rows) exist");
    }
    if (Load(folder, kWeatherDef, weather))
    {
        uint32_t named = 0;
        for (const wdc5::Row& r : weather.Rows()) named += weather.Value(r, "WindSettingsID") ? 1 : 0;
        std::printf("     %u weathers name a WindSettings row\n", named);
        Check(named > 0, "Weather: some weathers name a WindSettings row");
        const wdc5::Row* w21 = weather.Find(21);
        Check(w21 && weather.Value(*w21, "WindSettingsID") == 13,
              "Weather 21 (a rain the client's Weather.dbc also holds) names WindSettings 13");
        const wdc5::Row* w5 = weather.Find(5);
        Check(w5 && weather.Value(*w5, "WindSettingsID") == 0, "Weather 5 (heavy rain, the server's) names none: the area's row, blown harder");
    }
    if (Load(folder, kAreaDef, area))
    {
        const wdc5::Row* a9621 = area.Find(9621);
        Check(a9621 && area.Value(*a9621, "WindSettingsID") == 13 && area.Value(*a9621, "ParentAreaID") == 9042,
              "AreaTable 9621 (Stormsong): WindSettings 13, parent 9042");
        const wdc5::Row* a9734 = area.Find(9734);
        Check(a9734 && area.Value(*a9734, "WindSettingsID") == 11, "AreaTable 9734 (Arathi, BfA): WindSettings 11");
        uint32_t named = 0, terremine = 0, floodgate = 0, windy = 0;
        for (const wdc5::Row& r : area.Rows())
        {
            const uint32_t wind = area.Value(r, "WindSettingsID");
            named += wind ? 1 : 0;
            const uint32_t map = area.Value(r, "ContinentID");
            if (map == 2706 || map == 2773)
            {
                (map == 2706 ? terremine : floodgate) += 1;
                windy += wind ? 1 : 0;
            }
        }
        std::printf("     %zu areas, %u name a WindSettings row; maps 2706 and 2773: %u and %u areas, %u naming one\n", area.Rows().size(),
                    named, terremine, floodgate, windy);
        Check(named > 0 && terremine > 0 && floodgate > 0 && windy == 0,
              "AreaTable: the maps 2706 and 2773 have areas, none naming a row (the default row there)");
    }
    if (Load(folder, kModifiersDef, modifiers) && Load(folder, kModifierModelsDef, models))
    {
        uint32_t found = 0;
        for (const wdc5::Row& r : models.Rows()) found += modifiers.Find(models.Value(r, "BoneWindModifierID")) ? 1 : 0;
        std::printf("     %zu models, %u with their modifier\n", models.Rows().size(), found);
        Check(found > 0 && found == models.Rows().size(), "BoneWindModifierModel: every model finds its BoneWindModifiers row");
    }
    return test::Result();
}
