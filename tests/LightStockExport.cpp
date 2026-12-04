// SPDX-License-Identifier: GPL-3.0-or-later
// The light stock test on real files: the retail tables of a map's export joined to the client's own 3.3.5 tables (read
// from its .dbc files), then compared with the same rows once converted to the client's format by another tool.

#include "LightStockFixture.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_set>
#include <vector>

namespace test::light
{
    struct Dbc
    {
        uint32_t fields = 0;
        std::vector<std::vector<uint32_t>> rows;
        std::string strings;
        const char* Text(uint32_t at) const { return at < strings.size() ? strings.c_str() + at : ""; }
    };

    bool ReadDbc(const std::filesystem::path& file, Dbc& out)
    {
        std::ifstream in(file, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (bytes.size() < 20 || bytes.compare(0, 4, "WDBC") != 0)
            return false;
        uint32_t head[4];
        std::memcpy(head, bytes.data() + 4, sizeof head);
        out.fields = head[1];
        for (uint32_t r = 0; r < head[0]; ++r)
        {
            std::vector<uint32_t> row(head[1]);
            std::memcpy(row.data(), bytes.data() + 20 + size_t(r) * head[2], 4 * size_t(head[1]));
            out.rows.push_back(std::move(row));
        }
        out.strings = bytes.substr(20 + size_t(head[0]) * head[2], head[3]);
        return true;
    }

    std::string Stem(std::string path)
    {
        std::transform(path.begin(), path.end(), path.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const size_t slash = path.find_last_of("\\/");
        if (slash != std::string::npos)
            path = path.substr(slash + 1);
        const size_t dot = path.find_last_of('.');
        return dot == std::string::npos ? path : path.substr(0, dot);
    }

    void ExportRows(const char* root, const char* stockDir, const char* oldDir)
    {
        Dbc sl, sp, ss;
        const std::filesystem::path dir = stockDir;
        if (!ReadDbc(dir / "Light.dbc", sl) || !ReadDbc(dir / "LightParams.dbc", sp) || !ReadDbc(dir / "LightSkybox.dbc", ss))
        {
            Check(false, "the client's 3.3.5 Light, LightParams and LightSkybox tables read");
            return;
        }
        Check(sl.fields == 15 && sp.fields == 9 && ss.fields == 3,
              "the client's files hold 15, 9 and 3 columns: the records' (LightRec, LightParamsRec, LightSkyboxRec)");
        Client c;
        std::vector<LightRec> lights;
        std::vector<LightParamsRec> sets;
        std::vector<LightSkyboxRec> boxes;
        for (const auto& r : sl.rows)
            std::memcpy(&lights.emplace_back(), r.data(), sizeof(LightRec));
        for (const auto& r : sp.rows)
            std::memcpy(&sets.emplace_back(), r.data(), sizeof(LightParamsRec));
        for (const auto& r : ss.rows)
            boxes.push_back({static_cast<int32_t>(r[0]), reinterpret_cast<void*>(uintptr_t(r[1])), static_cast<int32_t>(r[2])});
        Fill(c.light, lights);
        Fill(c.params, sets);
        Fill(c.skybox, boxes, ss.strings);

        files::g_files.clear();
        files::g_folders = {root};
        tables::SetRetailLights(true);
        tables::JoinLightTables(&c.light.db, &c.params.db, &c.skybox.db, nullptr);
        files::g_folders.clear();   // the made-up files' part reads no real file
        const tables::LightPlan& plan = tables::LastLightPlan();
        std::printf("     %zu Light rows (maps", plan.lights.size());
        for (int32_t m : plan.maps)
            std::printf(" %d", m);
        std::printf("), %zu LightParams, %zu LightSkybox (%u without a path here: no FileDataID names); left out: %u of client "
                    "maps, %u ids; %u spheres emptied\n", plan.params.size(), plan.skyboxes.size(), plan.skyboxesUnnamed,
                    plan.lightsOnClientMaps, plan.lightsShadowed, plan.spheresEmptied);
        const auto has = [&](int32_t map) { return std::find(plan.maps.begin(), plan.maps.end(), map) != plan.maps.end(); };
        Check(has(2706) && has(2773), "Terremine (2706) and Floodgate (2773) are lit by the retail rows");
        const LightRec* g = At(c.light.db, 13346);
        Check(g && g->m_continentID == 2706 && g->m_gameCoords[0] == 0.0f && g->m_lightParamsID[0] == 6412 && g->m_lightParamsID[1] == 9 &&
                  g->m_lightParamsID[4] == 3,
              "2706's global light 13346: sets 6412, 9, 3, found through the client's index");
        Check(At(c.light.db, 14357) && At(c.light.db, 14357)->m_continentID == 2773 && At(c.light.db, 14357)->m_lightParamsID[0] == 6582,
              "2773's light 14357: set 6582");
        Check(c.light.db.m_numRecords == int32_t(lights.size() + plan.lights.size()) &&
                  c.params.db.m_numRecords == int32_t(sets.size() + plan.params.size()) &&
                  c.skybox.db.m_numRecords == int32_t(boxes.size() + plan.skyboxes.size()),
              "the three tables hold the client's rows then the plan's");

        if (!oldDir || !*oldDir)
        {
            std::printf("skipped: the converted tables' parity needs WXL_LIGHT_OLD_DBC\n");
            return;
        }
        Dbc ol, op, os;
        const std::filesystem::path od = oldDir;
        if (!ReadDbc(od / "light.dbc", ol) || !ReadDbc(od / "lightparams.dbc", op) || !ReadDbc(od / "lightskybox.dbc", os))
        {
            Check(false, "the converted light.dbc, lightparams.dbc and lightskybox.dbc read");
            return;
        }
        constexpr uint32_t kOldBase = 1000;   // the converted tables' LightParams and LightSkybox ids: retail's plus 1000
        constexpr float kOffset = 51200.0f / 3.0f;
        std::unordered_set<int32_t> clientLights, clientParams, clientBoxes;
        for (const LightRec& l : lights)
            clientLights.insert(l.m_id);
        for (const LightParamsRec& p : sets)
            clientParams.insert(p.m_id);
        for (const LightSkyboxRec& k : boxes)
            clientBoxes.insert(k.m_id);
        uint32_t compared = 0, same = 0, emptied = 0;
        for (const auto& r : ol.rows)
        {
            if (clientLights.count(static_cast<int32_t>(r[0])))
                continue;
            ++compared;
            const LightRec* l = At(c.light.db, static_cast<int32_t>(r[0]));
            if (!l)
            {
                std::printf("     Light %u of the converted table: not given\n", r[0]);
                continue;
            }
            // The converted table holds table coordinates: TransformMapCoord (0x007EAF60) gives the game's.
            const bool global = F(r[2]) == 0.0f && F(r[3]) == 0.0f && F(r[4]) == 0.0f;
            const float x = global ? 0.0f : kOffset - F(r[4]) / 36.0f, y = global ? 0.0f : kOffset - F(r[2]) / 36.0f;
            const float z = global ? 0.0f : F(r[3]) / 36.0f;
            // A sphere a retail zone light's polygon replaces is empty: the old rows hold it, the joined row does not.
            const bool zone = F(r[6]) / 36.0f > 0.0f && l->m_gameFalloff[1] == 0.0f && l->m_gameFalloff[0] == 0.0f;
            emptied += zone ? 1u : 0u;
            bool ok = static_cast<int32_t>(r[1]) == l->m_continentID && Near(x, l->m_gameCoords[0], 0.05f) &&
                      Near(y, l->m_gameCoords[1], 0.05f) && Near(z, l->m_gameCoords[2], 0.05f) &&
                      (global || zone || (Near(F(r[5]) / 36.0f, l->m_gameFalloff[0], 0.05f) && Near(F(r[6]) / 36.0f, l->m_gameFalloff[1], 0.05f)));
            for (int i = 0; i < 8; ++i)
                ok = ok && static_cast<int32_t>(r[7 + i] ? r[7 + i] - kOldBase : 0) == l->m_lightParamsID[i];
            same += ok ? 1u : 0u;
            if (!ok)
                std::printf("     Light %u differs from the converted row\n", r[0]);
        }
        std::printf("     %u Light rows of the converted table compared, %u the same, %u without their sphere\n", compared, same, emptied);
        Check(compared && same == compared && emptied <= plan.spheresEmptied,
              "every retail Light row the converted table held is given: map, place, falloffs, sets; a zone light's sphere empty");

        uint32_t pCompared = 0, pSame = 0;
        for (const auto& r : op.rows)
        {
            if (r[0] <= kOldBase || clientParams.count(static_cast<int32_t>(r[0] - kOldBase)))
                continue;   // the client's own row of that id answers it (retail 3 and 9: the death and underwater sets)
            ++pCompared;
            const LightParamsRec* p = At(c.params.db, static_cast<int32_t>(r[0] - kOldBase));
            const bool ok = p && static_cast<uint32_t>(p->m_highlightSky) == r[1] &&
                            static_cast<uint32_t>(r[2] ? r[2] - kOldBase : 0) == static_cast<uint32_t>(p->m_lightSkyboxID) &&
                            Near(F(r[4]), p->m_glow) && Near(F(r[5]), p->m_waterShallowAlpha) && Near(F(r[6]), p->m_waterDeepAlpha) &&
                            Near(F(r[7]), p->m_oceanShallowAlpha) && Near(F(r[8]), p->m_oceanDeepAlpha);
            pSame += ok ? 1u : 0u;
            if (!ok)
                std::printf("     LightParams %u differs from the converted row %u\n", r[0] - kOldBase, r[0]);
        }
        std::printf("     %u LightParams rows of the converted table compared, %u the same\n", pCompared, pSame);
        Check(pCompared && pSame == pCompared, "every retail LightParams row the converted table held: highlight, skybox, glow, alphas");

        uint32_t sCompared = 0, sSame = 0;
        for (const auto& r : os.rows)
        {
            if (r[0] <= kOldBase || !tables::IsModelPath(os.Text(r[1])) || clientBoxes.count(static_cast<int32_t>(r[0] - kOldBase)))
                continue;   // a label was never a model the client could open; the client's own row of 81 answers its id
            ++sCompared;
            const LightSkyboxRec* k = At(c.skybox.db, static_cast<int32_t>(r[0] - kOldBase));
            const bool ok = k && Stem(tables::TextOf(k->m_name)) == Stem(os.Text(r[1])) && static_cast<uint32_t>(k->m_flags) == r[2];
            sSame += ok ? 1u : 0u;
            if (!ok)
                std::printf("     LightSkybox %u (%s) differs\n", r[0] - kOldBase, os.Text(r[1]));
        }
        std::printf("     %u LightSkybox rows with a model path compared, %u the same\n", sCompared, sSame);
        Check(sCompared && sSame == sCompared, "every retail skybox the converted table could open: the same model, the same flags");
    }
}
