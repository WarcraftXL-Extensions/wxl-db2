// SPDX-License-Identifier: GPL-3.0-or-later
// The client's Light, LightParams and LightSkybox beside Wow.exe's own code (the stock image):
//  - the client's records and tables as the stock code reads them: TransformLights' stride and where it sits in the
//    client's start, the tables' globals, the fields the lighting code reads;
//  - which retail rows join (made-up retail files served through the client's file layer, the client's tables laid by
//    hand): the Light rows of a map the client lights none of, every set and skybox of an id the client lacks, the client's
//    row of an id it holds kept, a skybox's model by its FileDataID or its own path, the spheres of the lights a zone light
//    names emptied, one index by id, the string block kept, the setting off, no retail file;
//  - on real files (tests/LightStockExport.cpp; WXL_DB2_LIGHT_ROOT: a folder holding DBFilesClient\ with the retail tables,
//    WXL_LIGHT_STOCK_DBC: a folder with the client's Light.dbc, LightParams.dbc, LightSkybox.dbc; WXL_LIGHT_OLD_DBC,
//    optional: a folder with the light.dbc, lightparams.dbc and lightskybox.dbc once converted from the same tables, their
//    ids retail's plus 1000) the rows a map's export gets, and that they are the rows the converted files gave.
// Skipped (77) without Wow.exe; the real-file part is skipped without its folders.

#include "LightStockFixture.hpp"

#include "wxl/offsets/free/G.hpp"
#include "wxl/offsets/free/T.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
    using namespace test;
    using namespace test::light;

    void Layouts()
    {
        namespace off = wxl::offsets;
        // ClientDBInitialize ends with InitLights(1) (0x00634E4D push 1; call 0x007EB060), a jump to TransformLights
        // 0x007EB010: cdecl (transform), a plain prologue, the count at +8 and the records at +0x1C of the table at
        // 0x00AF4A28, 0x3C bytes a record; the join follows it, so the retail rows are never transformed.
        Check(off::TransformLights == 0x007EB010 && off::g_lightDB == 0x00AF4A28 && off::g_lightParamsDB == 0x00AF4A04 &&
                  off::g_lightSkyboxDB == 0x00AF4998,
              "the offsets: TransformLights 0x007EB010, the three tables' globals");
        Check(Bytes(0x00634E4D, {0x6A, 0x01, 0xE8, 0x0C, 0x62, 0x1B, 0x00}) &&
                  Bytes(0x007EB060, {0x55, 0x8B, 0xEC, 0x5D, 0xE9, 0xA7, 0xFF, 0xFF, 0xFF}),
              "ClientDBInitialize calls InitLights(1) 0x007EB060, which jumps to TransformLights 0x007EB010");
        Check(Bytes(0x007EB010, {0x55, 0x8B, 0xEC, 0xA1, 0x30, 0x4A, 0xAF, 0x00}) && Bytes(0x007EB020, {0x8B, 0x5D, 0x08}) &&
                  Bytes(0x007EB02E, {0xA1, 0x44, 0x4A, 0xAF, 0x00}) && Bytes(0x007EB04B, {0x83, 0xC7, 0x3C}) &&
                  Bytes(0x007EB056, {0xC3}) && sizeof(LightRec) == 0x3C,
              "TransformLights: cdecl (transform), the count +8 and the records +0x1C of 0x00AF4A28, 0x3C a record");
        // GetLightParams 0x007EB180: the light's set at [light + 0x1C + slot * 4], then LightParams 0x00AF4A04 by id (min
        // id +0x10, max id +0xC, by-id array +0x20).
        Check(Bytes(0x007EB189, {0x8B, 0x44, 0x81, 0x1C}) && Bytes(0x007EB18D, {0x8B, 0x0D, 0x14, 0x4A, 0xAF, 0x00}) &&
                  Bytes(0x007EB197, {0x3B, 0x05, 0x10, 0x4A, 0xAF, 0x00}) && Bytes(0x007EB19F, {0x8B, 0x15, 0x24, 0x4A, 0xAF, 0x00}),
              "GetLightParams: the light's sets at +0x1C, LightParams by id (+0x10 min, +0xC max, +0x20 by id of 0x00AF4A04)");
        // SetColors 0x007F3230: the set's skybox id at +8, LightSkybox 0x00AF4998 by id, its name +4 and flags +8.
        Check(Bytes(0x007F3511, {0x8B, 0x0D, 0xA8, 0x49, 0xAF, 0x00}) && Bytes(0x007F3522, {0x8B, 0x47, 0x08}) &&
                  Bytes(0x007F352D, {0x3B, 0x05, 0xA4, 0x49, 0xAF, 0x00}) && Bytes(0x007F353B, {0x8B, 0x0D, 0xB8, 0x49, 0xAF, 0x00}) &&
                  Bytes(0x007F354C, {0x8B, 0x50, 0x08, 0x8B, 0x78, 0x04, 0x52, 0xE8}),
              "SetColors: LightSkybox by id (+0x10, +0xC, +0x20 of 0x00AF4998), its name +4 and flags +8 to GetOverrideSky");
        // LoadLightingBands' reads of the set: +4 integer, +8 skybox, +0xC cloud type, +0x10 glow, +0x14..+0x20 the alphas.
        Check(Bytes(0x007EC1C7, {0xDB, 0x47, 0x04}) && Bytes(0x007EC1D0, {0xD9, 0x47, 0x10}) && Bytes(0x007EC1D6, {0xD9, 0x47, 0x14}) &&
                  Bytes(0x007EC1DC, {0xD9, 0x47, 0x18}) && Bytes(0x007EC1E2, {0xD9, 0x47, 0x1C}) && Bytes(0x007EC1E8, {0xD9, 0x47, 0x20}) &&
                  Bytes(0x007EC1EE, {0x8B, 0x47, 0x08}) && Bytes(0x007EC208, {0x8B, 0x7F, 0x0C}) && sizeof(LightParamsRec) == 0x24,
              "LightParamsRec: +4 highlight (int), +8 skybox, +0xC cloud type, +0x10 glow, +0x14..+0x20 the four alphas");
        // DoAreaLights: zone lights on (0x00AF4A68 = 1), a sphere's falloff end at +0x18 under 3.0 skipped while they are.
        Check(*reinterpret_cast<const int*>(0x00AF4A68) == 1 && Bytes(0x007F1420, {0x83, 0x3D, 0x68, 0x4A, 0xAF, 0x00, 0x00}) &&
                  Bytes(0x007F143A, {0xD8, 0x58, 0x18}) && *reinterpret_cast<const float*>(0x009EBBC4) == 3.0f,
              "DoAreaLights: with zone lights on, a sphere of falloff end under 3 yards is skipped");
    }

    void Plan()
    {
        tables::ClientLightIds client;
        client.lights = {1, 2, 13000};
        client.maps = {0, 1};
        client.params = {1, 3, 9};
        client.skyboxes = {81};
        tables::RetailLights retail;
        const auto light = [](uint32_t id, int32_t map, float x, float y, float z, uint32_t clear) {
            tables::RetailLight r;
            r.id = id, r.map = map, r.position[0] = x, r.position[1] = y, r.position[2] = z;
            r.falloffStart = 100.0f, r.falloffEnd = 120.0f, r.params[0] = clear, r.params[1] = 9, r.params[4] = 3;
            return r;
        };
        retail.lights = {light(13346, 2706, 0, 0, 0, 6412), light(13506, 2706, -338.677f, 68.552f, -185.308f, 6463),
                         light(9000, 0, 10, 20, 30, 6000), light(13000, 2773, 1, 2, 3, 6605), light(13346, 2706, 5, 5, 5, 1)};
        retail.zoneLightIds = {13506};
        retail.params = {{6412, 1, 0, 0.25f, 0.5f, 0.2f, 0.3f, 0.25f}, {3, 0, 81, 0.6f, 0.5f, 1.0f, 0.75f, 1.0f},
                         {6582, 0, 440, 0.0f, 0.5f, 1.0f, 0.75f, 1.0f}};
        retail.skyboxes = {{81, "ENVIRONMENTS\\Stars\\DeathSkybox.mdx", 0, 111},
                           {440, "8XP Siege of Boralus", 3, 2000001},
                           {331, "Environments\\Stars\\HighMountain_Sky01_Layer01.m2", 15, 0},
                           {416, "7XP Azerite BG", 15, 2000002}};
        const tables::LightPlan plan = tables::PlanLightRows(retail, client, &NameOf);

        Check(plan.lights.size() == 2 && plan.lights[0].m_id == 13346 && plan.lights[1].m_id == 13506,
              "the Light rows of a map the client lights none of, of ids it lacks");
        Check(plan.lightsOnClientMaps == 1 && plan.lightsShadowed == 2,
              "left out: a row of a client map, a row of an id it holds, a second row of an id");
        Check(plan.maps.size() == 1 && plan.maps[0] == 2706, "the maps lit by the retail rows (2773's only row was left out)");
        const LightRec& point = plan.lights[1];
        Check(point.m_continentID == 2706 && Near(point.m_gameCoords[0], -338.677f) && Near(point.m_gameCoords[1], 68.552f) &&
                  Near(point.m_gameCoords[2], -185.308f) && point.m_lightParamsID[0] == 6463 && point.m_lightParamsID[1] == 9 &&
                  point.m_lightParamsID[4] == 3 && point.m_lightParamsID[2] == 0,
              "a light in game coordinates, its eight sets under the retail ids");
        Check(point.m_gameFalloff[0] == 0.0f && point.m_gameFalloff[1] == 0.0f && plan.spheresEmptied == 1 &&
                  plan.lights[0].m_gameCoords[0] == 0.0f && Near(plan.lights[0].m_gameFalloff[1], 120.0f),
              "the light a zone light names has no sphere; the global light keeps its falloffs");
        Check(plan.params.size() == 2 && plan.params[0].m_id == 6412 && plan.params[1].m_id == 6582 && plan.paramsShadowed == 1,
              "every LightParams row of an id the client lacks; its own row of 3 kept");
        const LightParamsRec& s = plan.params[0];
        Check(s.m_highlightSky == 1 && s.m_lightSkyboxID == 0 && s.m_cloudTypeID == 0 && Near(s.m_glow, 0.25f) &&
                  Near(s.m_waterShallowAlpha, 0.5f) && Near(s.m_waterDeepAlpha, 0.2f) && Near(s.m_oceanShallowAlpha, 0.3f) &&
                  Near(s.m_oceanDeepAlpha, 0.25f) && plan.params[1].m_lightSkyboxID == 440,
              "a set's record: highlight, glow and alphas as retail's, its skybox id, the cloud type 0");
        Check(plan.skyboxes.size() == 2 && plan.skyboxesShadowed == 1 && plan.skyboxesUnnamed == 1,
              "skyboxes: the client's 81 kept, a label without a named FileDataID left out");
        Check(plan.skyboxes[0].record.m_id == 440 && plan.skyboxes[0].fromFileDataId && plan.skyboxes[0].record.m_flags == 3 &&
                  plan.skyboxes[0].path == "environments\\stars\\8xp_siegeofboralus_sky.m2",
              "skybox 440: the model of its SkyboxFileDataID, its flags");
        Check(plan.skyboxes[1].record.m_id == 331 && !plan.skyboxes[1].fromFileDataId &&
                  plan.skyboxes[1].path == "Environments\\Stars\\HighMountain_Sky01_Layer01.m2",
              "skybox 331: no FileDataID name, its own name is a model's path");
        Check(tables::IsModelPath("a\\b.M2") && tables::IsModelPath("x.mdx") && tables::IsModelPath("x.MDL") &&
                  !tables::IsModelPath("7XP Azerite BG") && !tables::IsModelPath(""),
              "a model's path ends in .m2, .mdx or .mdl");
    }

    void Joined()
    {
        const size_t live = files::g_live;
        {
            Client c;
            Fill(c.light, {LightOf(1, 0, 1, 2, 3, 1), LightOf(2, 1, 4, 5, 6, 2), LightOf(13000, 1, 7, 8, 9, 3)});
            Fill(c.params, {ParamsOf(1, 0.1f), ParamsOf(3, 0.6f), ParamsOf(9, 0.9f)});
            const std::string names(std::string(1, '\0') + "ENVIRONMENTS\\Stars\\DeathSkybox.mdx");
            LightSkyboxRec death{81, reinterpret_cast<void*>(uintptr_t(1)), 5};
            Fill(c.skybox, {death}, names);
            const void* const oldRecords = c.light.db.m_records;

            files::g_files.clear();
            Serve("dbfilesclient\\light.db2", 0x5F16BC84, catalog::kLightDefinition,
                  {RetailLight(13346, 2706, 0, 0, 0, 6412), RetailLight(13506, 2706, -338.677f, 68.552f, -185.308f, 6463),
                   RetailLight(9000, 0, 10, 20, 30, 6000), RetailLight(13000, 2773, 1, 2, 3, 6605)});
            Serve("dbfilesclient\\lightparams.db2", 0xA7F31923, catalog::kLightParamsDefinition,
                  {RetailParams(6412, 1, 0, 7, 0.25f), RetailParams(3, 0, 81, 0, 9.0f), RetailParams(6582, 0, 440, 0, 0.0f),
                   RetailParams(0, 0, 0, 0, 0.0f)});
            Serve("dbfilesclient\\lightskybox.db2", 0x9D4956FF, catalog::kLightSkyboxDefinition,
                  {RetailSkybox(81, "ENVIRONMENTS\\Stars\\DeathSkybox.mdx", 0, 111), RetailSkybox(440, "8XP Siege of Boralus", 3, 2000001),
                   RetailSkybox(331, "Environments\\Stars\\HighMountain_Sky01_Layer01.m2", 15, 0),
                   RetailSkybox(416, "7XP Azerite BG", 15, 2000002)});
            // Zone light 2600 names Light 13506 and has a polygon; 2601 names 13346 with two points: no polygon.
            const auto& zl = catalog::kZoneLightDefinition;
            const auto zone = [&](uint32_t id, uint32_t map, uint32_t light) {
                Row r;
                r.id = id;
                r.values.assign(Total(zl), 0);
                r.values[Flat(zl, "MapID")] = map, r.values[Flat(zl, "LightID")] = light;
                return r;
            };
            Serve("dbfilesclient\\zonelight.db2", 0, zl, {zone(2600, 2706, 13506), zone(2601, 2706, 13346)});
            const auto point = [](uint32_t id, uint32_t zoneId) {
                Row r;
                r.id = id, r.values = {U(float(id)), U(0.0f), id}, r.parent = zoneId;
                return r;
            };
            Serve("dbfilesclient\\zonelightpoint.db2", 0, catalog::kZoneLightPointDefinition,
                  {point(1, 2600), point(2, 2600), point(3, 2600), point(4, 2601), point(5, 2601)});

            tables::SetRetailLights(false);
            tables::JoinLightTables(&c.light.db, &c.params.db, &c.skybox.db, &NameOf);
            Check(c.light.db.m_numRecords == 3 && c.light.db.m_records == oldRecords && c.params.db.m_numRecords == 3 &&
                      c.skybox.db.m_numRecords == 1,
                  "RetailLights off: the client's three tables stay as they were");

            tables::SetRetailLights(true);
            tables::JoinLightTables(&c.light.db, &c.params.db, &c.skybox.db, &NameOf);
            const tables::Report& rl = tables::LightTableReport(LightTable::Light);
            Check(rl.outcome == tables::Outcome::Loaded && rl.stockRows == 3 && rl.addedRows == 2 && rl.rows == 5 &&
                      c.light.db.m_numRecords == 5 && c.light.db.m_minID == 1 && c.light.db.m_maxID == 13506,
                  "Light: the client's 3 rows kept, retail's 13346 and 13506 added, one index over them all");
            const LightRec* a = At(c.light.db, 13506);
            const LightRec* g = At(c.light.db, 13346);
            Check(a && g && a->m_continentID == 2706 && Near(a->m_gameCoords[0], -338.677f) && Near(a->m_gameCoords[2], -185.308f) &&
                      a->m_lightParamsID[0] == 6463 && a->m_lightParamsID[4] == 3 && g->m_gameCoords[0] == 0.0f &&
                      g->m_lightParamsID[0] == 6412 && g->m_lightParamsID[1] == 9,
                  "Light: the added rows found by id, in game coordinates, with their sets");
            Check(a && a->m_gameFalloff[0] == 0.0f && a->m_gameFalloff[1] == 0.0f && g && Near(g->m_gameFalloff[1], 120.0f),
                  "Light: the light a zone light with a polygon names has no sphere, the one of a two-point zone keeps it");
            const LightRec* own = At(c.light.db, 2);
            Check(own && own->m_continentID == 1 && Near(own->m_gameCoords[1], 5.0f) && Near(own->m_gameFalloff[1], 6.0f) &&
                      At(c.light.db, 13000) && At(c.light.db, 13000)->m_continentID == 1 && !At(c.light.db, 9000) &&
                      !At(c.light.db, 5000),
                  "Light: the client's own rows untouched, 13000 its own, 9000 (a client map) not added, a free id none");

            const tables::Report& rp = tables::LightTableReport(LightTable::LightParams);
            Check(rp.outcome == tables::Outcome::Loaded && rp.stockRows == 3 && rp.addedRows == 2 && c.params.db.m_numRecords == 5 &&
                      At(c.params.db, 6412) && At(c.params.db, 6582) && !At(c.params.db, 0),
                  "LightParams: 6412 and 6582 added, the row of id 0 left out");
            Check(Near(At(c.params.db, 3)->m_glow, 0.6f) && At(c.params.db, 6412)->m_cloudTypeID == 0 &&
                      At(c.params.db, 6582)->m_lightSkyboxID == 440 && Near(At(c.params.db, 6412)->m_oceanShallowAlpha, 0.3f),
                  "LightParams: 3 the client's own, the cloud type 0, a set's skybox under its retail id");

            const tables::Report& rs = tables::LightTableReport(LightTable::LightSkybox);
            const LightSkyboxRec* death81 = At(c.skybox.db, 81);
            const LightSkyboxRec* boralus = At(c.skybox.db, 440);
            const LightSkyboxRec* high = At(c.skybox.db, 331);
            Check(rs.outcome == tables::Outcome::Loaded && c.skybox.db.m_numRecords == 3 && !At(c.skybox.db, 416) &&
                      tables::LastLightPlan().skyboxesUnnamed == 1 && tables::LastLightPlan().skyboxesShadowed == 1,
                  "LightSkybox: 440 and 331 added, the label of 416 without a model left out, the client's 81 kept");
            Check(death81 && boralus && high && death81->m_flags == 5 && boralus->m_flags == 3 &&
                      std::strcmp(tables::TextOf(death81->m_name), "ENVIRONMENTS\\Stars\\DeathSkybox.mdx") == 0 &&
                      std::strcmp(tables::TextOf(boralus->m_name), "environments\\stars\\8xp_siegeofboralus_sky.m2") == 0 &&
                      std::strcmp(tables::TextOf(high->m_name), "Environments\\Stars\\HighMountain_Sky01_Layer01.m2") == 0,
                  "LightSkybox: the client's name and flags kept, 440's model by its FileDataID, 331's by its own path");
            Check(tables::TextOf(death81->m_name) >= c.skybox.db.m_strings && tables::TextOf(boralus->m_name) > c.skybox.db.m_strings &&
                      files::g_blocks.count(const_cast<char*>(c.skybox.db.m_strings)) == 1,
                  "LightSkybox: the names in one string block of the client's allocator");

            // The same join again: the ids are held now, nothing to add, the tables stay.
            const LightRec* before = c.light.db.m_records;
            tables::JoinLightTables(&c.light.db, &c.params.db, &c.skybox.db, &NameOf);
            Check(c.light.db.m_records == before && c.light.db.m_numRecords == 5,
                  "a second join adds nothing: the tables stay");

            // No retail file: the client's own tables, and the reason said.
            files::g_files.clear();
            const LightRec* kept = c.light.db.m_records;
            tables::JoinLightTables(&c.light.db, &c.params.db, &c.skybox.db, &NameOf);
            Check(c.light.db.m_records == kept && c.light.db.m_numRecords == 5, "no retail file: the tables stay");
        }
        Check(files::g_live == live, "every block the tables held is the client's to free: none left");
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
    test::files::Install();
    test::light::tables::SetLightLog([](bool warning, const char* text) { std::printf("     log%s: %s\n", warning ? " (warning)" : "", text); });
    Layouts();
    Plan();
    // The real files before the made-up ones: the catalogue keeps a refusal for the process, and Joined ends with
    // Light.db2 absent, so a later read of the real Light.db2 would be refused.
    const char* root = std::getenv("WXL_DB2_LIGHT_ROOT");
    const char* stock = std::getenv("WXL_LIGHT_STOCK_DBC");
    const char* old = std::getenv("WXL_LIGHT_OLD_DBC");
    if (root && *root && stock && *stock)
        test::light::ExportRows(root, stock, old);
    else
        std::printf("skipped: the export's rows need WXL_DB2_LIGHT_ROOT and WXL_LIGHT_STOCK_DBC\n");
    Joined();
    return wxl::stock::Result();
}
