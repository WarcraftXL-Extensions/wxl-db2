// SPDX-License-Identifier: GPL-3.0-or-later
// The retail light rows made into the client's Light, LightParams and LightSkybox records and joined to its tables.

#include "tables/LightTables.hpp"

#include "catalog/Catalog.hpp"
#include "catalog/gen/Light.gen.hpp"
#include "catalog/gen/LightParams.gen.hpp"
#include "catalog/gen/LightSkybox.gen.hpp"
#include "catalog/gen/ZoneLight.gen.hpp"
#include "catalog/gen/ZoneLightPoint.gen.hpp"
#include "names/PackNames.hpp"
#include "tables/TableTexts.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/G.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        using client::LightParamsRec;
        using client::LightRec;
        using client::LightSkyboxRec;
        using client::WowClientDB_Light;

        // Only the id and the texts matter to the join: the records are written whole, the ids at +0.
        constexpr Bound kIdOnly[] = { { 0, Kind::Id, 0, 0, Cast::Copy } };
        constexpr Bound kIdAndName[] = { { 0, Kind::Id, 0, 0, Cast::Copy },
                                         { offsetof(LightSkyboxRec, m_name), Kind::String, 1, 0, Cast::Copy } };
        const TableBinding kLightBinding = { "Light", "DBFilesClient\\Light.db2", 0, sizeof(LightRec), {}, kIdOnly, {}, {}, 0,
                                             false };
        const TableBinding kParamsBinding = { "LightParams", "DBFilesClient\\LightParams.db2", 0, sizeof(LightParamsRec), {},
                                              kIdOnly, {}, {}, 0, false };
        const TableBinding kSkyboxBinding = { "LightSkybox", "DBFilesClient\\LightSkybox.db2", 0, sizeof(LightSkyboxRec), {},
                                              kIdAndName, {}, {}, 0, false };

        constexpr size_t kTables = static_cast<size_t>(LightTable::Count);
        constexpr size_t kMapsTold = 24;

        Report g_reports[kTables];
        LightPlan g_plan;
        bool g_on = true;
        LogFn g_log = nullptr;

        void Log(bool warning, const char* text)
        {
            if (g_log)
                g_log(warning, text);
        }

        float Float(const Table& t, const wdc5::Row& row, size_t field, size_t element = 0)
        {
            return std::bit_cast<float>(t.Value(row, field, element));
        }

        bool EndsWith(const std::string& s, const char* tail)
        {
            const size_t n = std::strlen(tail);
            if (s.size() < n)
                return false;
            for (size_t i = 0; i < n; ++i)
                if (std::tolower(static_cast<unsigned char>(s[s.size() - n + i])) != tail[i])
                    return false;
            return true;
        }

        /// The view of a client table (every WowClientDB<T> has one layout, LightRecords.hpp).
        ClientTable View(void* db)
        {
            auto* d = static_cast<WowClientDB_Light<LightRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        template <class Rec>
        const Rec* StockRows(const WowClientDB_Light<Rec>& db, int32_t& count)
        {
            count = db.m_loaded && db.m_records && db.m_numRecords > 0 ? db.m_numRecords : 0;
            return count ? db.m_records : nullptr;
        }

        ClientLightIds ReadClientIds(const WowClientDB_Light<LightRec>& light, const WowClientDB_Light<LightParamsRec>& params,
                                     const WowClientDB_Light<LightSkyboxRec>& skybox)
        {
            ClientLightIds ids;
            int32_t count = 0;
            const LightRec* lights = StockRows(light, count);
            for (int32_t i = 0; i < count; ++i)
                ids.lights.insert(lights[i].m_id), ids.maps.insert(lights[i].m_continentID);
            const LightParamsRec* sets = StockRows(params, count);
            for (int32_t i = 0; i < count; ++i)
                ids.params.insert(sets[i].m_id);
            const LightSkyboxRec* boxes = StockRows(skybox, count);
            for (int32_t i = 0; i < count; ++i)
                ids.skyboxes.insert(boxes[i].m_id);
            return ids;
        }

        /// The bytes of the client's LightSkybox string block its rows reach. The table keeps no size for it, and the join
        /// carries the block's start over as the prefix of its own: the rows' names end the extent, the block's leading ""
        /// is kept. Strings no row names are not carried.
        uint32_t StockStringBytes(const WowClientDB_Light<LightSkyboxRec>& db)
        {
            int32_t count = 0;
            const LightSkyboxRec* rows = StockRows(db, count);
            if (!rows || !db.m_strings)
                return 0;
            size_t bytes = 1;
            for (int32_t i = 0; i < count; ++i)
            {
                const char* name = TextOf(rows[i].m_name);
                if (name >= db.m_strings)
                    bytes = std::max<size_t>(bytes, size_t(name - db.m_strings) + std::strlen(name) + 1);
            }
            return static_cast<uint32_t>(bytes);
        }

        /// `rows` in a block of the client's allocator, as JoinRows takes them; null when memory is out.
        template <class Rec>
        uint8_t* Records(const std::vector<Rec>& rows, const char* file)
        {
            auto* out = static_cast<uint8_t*>(
                wxl::game::Native<off::SMemAllocFn>(off::SMemAlloc)(sizeof(Rec) * rows.size(), file, 0, 0));
            if (out)
                std::memcpy(out, rows.data(), sizeof(Rec) * rows.size());
            return out;
        }

        template <class Rec>
        void JoinOne(LightTable which, const TableBinding& binding, void* db, uint32_t stringBytes, const std::vector<Rec>& rows)
        {
            if (rows.empty())
                return;
            const char* file = binding.table;
            uint8_t* records = Records(rows, file);
            if (!records)
            {
                char text[200];
                std::snprintf(text, sizeof text, "%s: no memory for the retail rows: the client's own table stays", binding.table);
                Log(true, text);
                return;
            }
            JoinRows(binding, View(db), stringBytes, records, static_cast<uint32_t>(rows.size()), file, 0,
                     g_reports[static_cast<size_t>(which)]);
        }

        /// One line for a retail table the join cannot read: absent (information) or refused (warning).
        void Refused(const char* file, bool absent, const std::string& error)
        {
            char text[320];
            if (absent)
                std::snprintf(text, sizeof text, "light tables: no %s in the archives: the client's own light tables", file);
            else
                std::snprintf(text, sizeof text, "light tables: %s refused (%s): the client's own light tables", file,
                              error.c_str());
            Log(!absent, text);
        }

        void Summarize(const LightPlan& plan, const RetailLights& retail)
        {
            std::string maps;
            for (size_t i = 0; i < plan.maps.size() && i < kMapsTold; ++i)
                maps += (maps.empty() ? "" : ", ") + std::to_string(plan.maps[i]);
            if (plan.maps.size() > kMapsTold)
                maps += ", ...";
            uint32_t byFileDataId = 0;
            for (const PlannedSkybox& sky : plan.skyboxes)
                byFileDataId += sky.fromFileDataId ? 1u : 0u;
            char text[900];
            std::snprintf(text, sizeof text, "light tables: %zu Light rows for %zu maps [%s] from Light.db2 (%u of maps the "
                          "client lights itself and %u of ids it holds left out, %u zone light spheres emptied, %u rows of id "
                          "0 left out), %zu LightParams rows (%u ids the client holds kept as its own), %zu LightSkybox "
                          "rows (%u models named by their FileDataID, %u without a model path left out, %u ids kept as the "
                          "client's)", plan.lights.size(), plan.maps.size(), maps.c_str(), plan.lightsOnClientMaps,
                          plan.lightsShadowed, plan.spheresEmptied, retail.unkeyed, plan.params.size(), plan.paramsShadowed,
                          plan.skyboxes.size(), byFileDataId, plan.skyboxesUnnamed, plan.skyboxesShadowed);
            Log(false, text);
        }
    }

    void SetRetailLights(bool on) { g_on = on; }

    bool IsModelPath(const char* name)
    {
        if (!name || !*name)
            return false;
        const std::string s(name);
        return EndsWith(s, ".m2") || EndsWith(s, ".mdx") || EndsWith(s, ".mdl");
    }

    void ReadRetailLights(const Table& light, const Table& params, const Table& skybox, const Table& zoneLight,
                          const Table& zonePoint, RetailLights& out)
    {
        out = RetailLights{};
        const size_t map = light.FieldIndex("ContinentID"), coords = light.FieldIndex("GameCoords"),
                     start = light.FieldIndex("GameFalloffStart"), end = light.FieldIndex("GameFalloffEnd"),
                     sets = light.FieldIndex("LightParamsID");
        out.lights.reserve(light.Rows().size());
        for (const wdc5::Row& row : light.Rows())
        {
            if (row.id == 0)
            {
                ++out.unkeyed;
                continue;
            }
            RetailLight r;
            r.id = row.id;
            r.map = static_cast<int32_t>(light.Value(row, map));
            for (size_t i = 0; i < 3; ++i)
                r.position[i] = Float(light, row, coords, i);
            r.falloffStart = Float(light, row, start);
            r.falloffEnd = Float(light, row, end);
            for (size_t i = 0; i < 8; ++i)
                r.params[i] = light.Value(row, sets, i);
            out.lights.push_back(r);
        }

        const size_t highlight = params.FieldIndex("HighlightSky"), skyboxId = params.FieldIndex("LightSkyboxID"),
                     glow = params.FieldIndex("Glow"), shallow = params.FieldIndex("WaterShallowAlpha"),
                     deep = params.FieldIndex("WaterDeepAlpha"), oceanShallow = params.FieldIndex("OceanShallowAlpha"),
                     oceanDeep = params.FieldIndex("OceanDeepAlpha");
        out.params.reserve(params.Rows().size());
        for (const wdc5::Row& row : params.Rows())
        {
            if (row.id == 0)
            {
                ++out.unkeyed;
                continue;
            }
            RetailLightParams r;
            r.id = row.id;
            r.highlightSky = params.Value(row, highlight);
            r.skyboxId = params.Value(row, skyboxId);
            r.glow = Float(params, row, glow);
            r.waterShallowAlpha = Float(params, row, shallow);
            r.waterDeepAlpha = Float(params, row, deep);
            r.oceanShallowAlpha = Float(params, row, oceanShallow);
            r.oceanDeepAlpha = Float(params, row, oceanDeep);
            out.params.push_back(r);
        }

        const size_t flags = skybox.FieldIndex("Flags"), fileDataId = skybox.FieldIndex("SkyboxFileDataID");
        for (const wdc5::Row& row : skybox.Rows())
        {
            if (row.id == 0)
            {
                ++out.unkeyed;
                continue;
            }
            RetailSkybox r;
            r.id = row.id;
            if (const char* name = skybox.String(row, "Name"))
                r.name = name;
            r.flags = skybox.Value(row, flags);
            r.fileDataId = skybox.Value(row, fileDataId);
            out.skyboxes.push_back(std::move(r));
        }

        // A zone light with fewer than three points has no polygon (Evaluate and ZoneLightsAt leave it out too).
        std::unordered_map<uint32_t, uint32_t> points;
        for (const wdc5::Row& row : zonePoint.Rows())
            ++points[row.parentId];
        const size_t lightId = zoneLight.FieldIndex("LightID");
        for (const wdc5::Row& row : zoneLight.Rows())
            if (const auto it = points.find(row.id); it != points.end() && it->second >= 3)
                out.zoneLightIds.insert(zoneLight.Value(row, lightId));
    }

    LightPlan PlanLightRows(const RetailLights& retail, const ClientLightIds& client, NameFn name)
    {
        LightPlan plan;
        std::unordered_set<int32_t> taken;
        for (const RetailLight& r : retail.lights)
        {
            const int32_t id = static_cast<int32_t>(r.id);
            if (client.maps.count(r.map))
            {
                ++plan.lightsOnClientMaps;
                continue;
            }
            if (client.lights.count(id) || !taken.insert(id).second)
            {
                ++plan.lightsShadowed;
                continue;
            }
            // GameCoords and the falloffs are the client's game coordinates in yards already, the space its records reach
            // after TransformMapCoord (Wow.exe 0x007EAF60): written as they are, after the client's transform ran.
            LightRec rec{};
            rec.m_id = id;
            rec.m_continentID = r.map;
            std::copy(std::begin(r.position), std::end(r.position), rec.m_gameCoords);
            rec.m_gameFalloff[0] = r.falloffStart;
            rec.m_gameFalloff[1] = r.falloffEnd;
            for (size_t i = 0; i < 8; ++i)
                rec.m_lightParamsID[i] = static_cast<int32_t>(r.params[i]);
            if (retail.zoneLightIds.count(r.id) && (rec.m_gameFalloff[0] != 0.0f || rec.m_gameFalloff[1] != 0.0f))
            {
                rec.m_gameFalloff[0] = rec.m_gameFalloff[1] = 0.0f;
                ++plan.spheresEmptied;
            }
            plan.lights.push_back(rec);
            if (std::find(plan.maps.begin(), plan.maps.end(), r.map) == plan.maps.end())
                plan.maps.push_back(r.map);
        }
        std::sort(plan.maps.begin(), plan.maps.end());

        taken.clear();
        for (const RetailLightParams& r : retail.params)
        {
            const int32_t id = static_cast<int32_t>(r.id);
            if (client.params.count(id) || !taken.insert(id).second)
            {
                plan.paramsShadowed += client.params.count(id) ? 1u : 0u;
                continue;
            }
            LightParamsRec rec{};
            rec.m_id = id;
            rec.m_highlightSky = static_cast<int32_t>(r.highlightSky);
            rec.m_lightSkyboxID = static_cast<int32_t>(r.skyboxId);
            rec.m_cloudTypeID = 0;   // retail's cloud types are not the client's
            rec.m_glow = r.glow;
            rec.m_waterShallowAlpha = r.waterShallowAlpha;
            rec.m_waterDeepAlpha = r.waterDeepAlpha;
            rec.m_oceanShallowAlpha = r.oceanShallowAlpha;
            rec.m_oceanDeepAlpha = r.oceanDeepAlpha;
            plan.params.push_back(rec);
        }

        taken.clear();
        for (const RetailSkybox& r : retail.skyboxes)
        {
            const int32_t id = static_cast<int32_t>(r.id);
            if (client.skyboxes.count(id) || !taken.insert(id).second)
            {
                plan.skyboxesShadowed += client.skyboxes.count(id) ? 1u : 0u;
                continue;
            }
            PlannedSkybox sky;
            sky.record.m_id = id;
            sky.record.m_flags = static_cast<int32_t>(r.flags);
            const char* byFileDataId = r.fileDataId && name ? name(r.fileDataId) : nullptr;
            if (byFileDataId && *byFileDataId)
            {
                sky.path = byFileDataId;
                sky.fromFileDataId = true;
            }
            else if (IsModelPath(r.name.c_str()))
                sky.path = r.name;
            else
            {
                ++plan.skyboxesUnnamed;
                continue;
            }
            plan.skyboxes.push_back(std::move(sky));
        }
        return plan;
    }

    void JoinLightTables(void* lightDb, void* paramsDb, void* skyboxDb, NameFn name)
    {
        for (Report& report : g_reports)
            report = Report{};
        g_plan = LightPlan{};
        if (!g_on)
        {
            Log(false, "light tables: retail rows off (RetailLights): the client's own Light, LightParams and LightSkybox");
            return;
        }
        RetailLights retail;
        {
            // Held only to read the rows: the tables are let go (freed unless another holder has them) at the brace.
            std::string error;
            bool absent = false;
            const catalog::Held light = catalog::Hold(catalog::kLight, &error, &absent);
            if (!light)
            {
                Refused("Light.db2", absent, error);
                return;
            }
            const catalog::Held params = catalog::Hold(catalog::kLightParams, &error, &absent);
            if (!params)
            {
                Refused("LightParams.db2", absent, error);
                return;
            }
            // Optional: a data without them gives sets no skybox, and no zone light a polygon.
            const catalog::Held skybox = catalog::Hold(catalog::kLightSkybox);
            const catalog::Held zones = catalog::Hold(catalog::kZoneLight);
            const catalog::Held points = zones ? catalog::Hold(catalog::kZoneLightPoint) : catalog::Held();
            ReadRetailLights(*light, *params, *skybox, *zones, *points, retail);
        }
        if (retail.lights.empty() || retail.params.empty())
        {
            Log(false, "light tables: Light.db2 or LightParams.db2 holds no row: the client's own light tables");
            return;
        }

        const auto& stockLight = *static_cast<const WowClientDB_Light<LightRec>*>(lightDb);
        const auto& stockParams = *static_cast<const WowClientDB_Light<LightParamsRec>*>(paramsDb);
        const auto& stockSkybox = *static_cast<const WowClientDB_Light<LightSkyboxRec>*>(skyboxDb);
        g_plan = PlanLightRows(retail, ReadClientIds(stockLight, stockParams, stockSkybox), name);
        const uint32_t skyboxStrings = StockStringBytes(stockSkybox);
        Summarize(g_plan, retail);

        // The client's LightRec and LightParamsRec hold no text: its string blocks go with the join, nothing points into them.
        JoinOne(LightTable::Light, kLightBinding, lightDb, 0, g_plan.lights);
        JoinOne(LightTable::LightParams, kParamsBinding, paramsDb, 0, g_plan.params);
        std::vector<LightSkyboxRec> skyboxes;
        skyboxes.reserve(g_plan.skyboxes.size());
        for (PlannedSkybox& sky : g_plan.skyboxes)
        {
            sky.record.m_name = FieldOf(sky.path.c_str());   // the plan holds the texts until the join packed them
            skyboxes.push_back(sky.record);
        }
        JoinOne(LightTable::LightSkybox, kSkyboxBinding, skyboxDb, skyboxStrings, skyboxes);
        for (PlannedSkybox& sky : g_plan.skyboxes)
            sky.record.m_name = nullptr;
    }

    void JoinClientLights()
    {
        static bool s_done = false;
        if (s_done)
            return;
        s_done = true;
        JoinLightTables(reinterpret_cast<void*>(off::g_lightDB), reinterpret_cast<void*>(off::g_lightParamsDB),
                        reinterpret_cast<void*>(off::g_lightSkyboxDB), &names::Name);
    }

    const Report& LightTableReport(LightTable table) { return g_reports[static_cast<size_t>(table)]; }

    const LightPlan& LastLightPlan() { return g_plan; }

    void SetLightLog(LogFn log)
    {
        g_log = log;
        SetJoinLog(log);
    }
}
