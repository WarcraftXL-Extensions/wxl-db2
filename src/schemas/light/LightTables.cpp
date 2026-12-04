// SPDX-License-Identifier: GPL-3.0-or-later
// Light, LightData, LightParams and LightSkybox: declarations, loading and indexing.

#include "LightTables.hpp"
#include "decode/Stopwatch.hpp"

#include "Guard.hpp"
#include "catalog/Catalog.hpp"
#include "catalog/gen/Light.gen.hpp"
#include "catalog/gen/LightData.gen.hpp"
#include "catalog/gen/LightParams.gen.hpp"
#include "catalog/gen/LightSkybox.gen.hpp"
#include "catalog/gen/ZoneLight.gen.hpp"
#include "catalog/gen/ZoneLightPoint.gen.hpp"

#include "wxl/Log.hpp"

#include <algorithm>
#include <bit>
#include <mutex>

using namespace wxl;

namespace wxl_db2::light
{
    namespace
    {
        // GameCoords and the falloffs of the retail table are the client's game coordinates already (yards, the
        // space Light.dbc rows reach after the stock client's TransformMapCoord, Wow.exe 0x007EAF60): no unit or axis
        // change. Checked on the table: Light 2 (-10666.67, 64, 0) is the stock row 2 (612096, 0, 998400) transformed.

        StoreStatus g_status;
        LightTables g_tables;
        std::once_flag g_loadOnce;

        float AsFloat(uint32_t v) { return std::bit_cast<float>(v); }

        template <class Columns, size_t N>
        void Resolve(const Table& table, const Columns& columns, Indices<N>& out)
        {
            for (size_t i = 0; i < N; ++i) out[i] = table.FieldIndex(columns[i].name);
        }

        /// Holds the four tables the store keeps for the session (the day curves point into LightData's rows, and the
        /// row readers walk Light, LightParams and LightSkybox). False when a required one is refused; the optional
        /// LightSkybox may be absent.
        bool LoadTables()
        {
            struct Slot
            {
                catalog::Held* table;
                const catalog::Entry* entry;
                uint32_t* count;
            };
            const Slot slots[] = {
                { &g_tables.light, &catalog::kLight, &g_status.lights },
                { &g_tables.data, &catalog::kLightData, &g_status.data },
                { &g_tables.params, &catalog::kLightParams, &g_status.params },
                { &g_tables.skybox, &catalog::kLightSkybox, &g_status.skyboxes },
            };
            bool requiredOk = true;
            for (const Slot& slot : slots)
            {
                std::string tableError;
                *slot.table = catalog::Hold(*slot.entry, &tableError);
                if (*slot.table) *slot.count = static_cast<uint32_t>((*slot.table)->Rows().size());
                if (*slot.table || !slot.entry->definition->required) continue;
                requiredOk = false;
                if (!g_status.error.empty()) g_status.error += " | ";
                g_status.error += std::string(slot.entry->definition->name) + ": " + tableError;
            }
            if (!requiredOk)
                for (const Slot& slot : slots) slot.table->Reset();
            return requiredOk;
        }

        void IndexPoints()
        {
            const Table& t = *g_tables.light;
            const size_t continent = t.FieldIndex("ContinentID");
            const size_t coords = t.FieldIndex("GameCoords");
            const size_t params = t.FieldIndex("LightParamsID");
            const size_t falloffStart = t.FieldIndex("GameFalloffStart");
            const size_t falloffEnd = t.FieldIndex("GameFalloffEnd");
            for (const wdc5::Row& row : t.Rows())
            {
                LightPoint point;
                point.id = row.id;
                point.paramsId = t.Value(row, params, 0);
                if (!point.paramsId) continue;
                const float rx = AsFloat(t.Value(row, coords, 0));
                const float ry = AsFloat(t.Value(row, coords, 1));
                const float rz = AsFloat(t.Value(row, coords, 2));
                point.global = rx == 0.0f && ry == 0.0f && rz == 0.0f;
                point.x = rx;
                point.y = ry;
                point.z = rz;
                point.falloffStart = AsFloat(t.Value(row, falloffStart));
                point.falloffEnd = AsFloat(t.Value(row, falloffEnd));
                g_tables.pointsByMap[static_cast<int>(t.Value(row, continent))].push_back(point);
            }
        }

        /// The polygons: ZoneLight rows with their points, the Light row each names for its clear-weather set. Optional
        /// tables, held only while the polygons are built.
        void IndexZones()
        {
            std::string error;
            const catalog::Held zoneLights = catalog::Hold(catalog::kZoneLight, &error);
            if (!zoneLights) return;
            const catalog::Held zonePoints = catalog::Hold(catalog::kZoneLightPoint, &error);
            if (!zonePoints) return;
            const Table& zl = *zoneLights;
            const Table& zp = *zonePoints;
            const size_t pos = zp.FieldIndex("Pos");
            const size_t order = zp.FieldIndex("PointOrder");
            const size_t lightId = zl.FieldIndex("LightID");
            const size_t zmin = zl.FieldIndex("Zmin");
            const size_t zmax = zl.FieldIndex("Zmax");
            const size_t mapId = zl.FieldIndex("MapID");
            std::unordered_map<uint32_t, std::vector<std::pair<uint32_t, std::pair<float, float>>>> byZone;
            for (const wdc5::Row& row : zp.Rows())
                byZone[row.parentId].push_back({ zp.Value(row, order),
                                                 { AsFloat(zp.Value(row, pos, 0)), AsFloat(zp.Value(row, pos, 1)) } });
            const Table& lights = *g_tables.light;
            const size_t params = lights.FieldIndex("LightParamsID");
            for (const wdc5::Row& row : zl.Rows())
            {
                ZonePolygon zone;
                zone.id = row.id;
                zone.lightId = zl.Value(row, lightId);
                zone.minZ = AsFloat(zl.Value(row, zmin));
                zone.maxZ = AsFloat(zl.Value(row, zmax));
                if (const wdc5::Row* light = lights.Find(zone.lightId))
                    zone.paramsId = lights.Value(*light, params, 0);
                auto points = byZone.find(row.id);
                if (points == byZone.end() || points->second.size() < 3) continue;
                std::sort(points->second.begin(), points->second.end(),
                          [](const auto& a, const auto& b) { return a.first < b.first; });
                zone.minX = zone.minY = 3.4e38f;
                zone.maxX = zone.maxY = -3.4e38f;
                for (const auto& [n, xy] : points->second)
                {
                    zone.points.push_back(xy);
                    zone.minX = std::min(zone.minX, xy.first);
                    zone.maxX = std::max(zone.maxX, xy.first);
                    zone.minY = std::min(zone.minY, xy.second);
                    zone.maxY = std::max(zone.maxY, xy.second);
                }
                g_tables.zonesByMap[static_cast<int>(zl.Value(row, mapId))].push_back(std::move(zone));
            }
        }

        void IndexDayCurves()
        {
            const Table& t = *g_tables.data;
            const size_t paramsId = t.FieldIndex("LightParamID");
            const size_t time = t.FieldIndex("Time");
            for (const wdc5::Row& row : t.Rows())
                // The time is half-minutes in the low 16 bits; bit 16 is set on every row of this build.
                g_tables.dayCurves[t.Value(row, paramsId)].push_back({ t.Value(row, time) & 0xFFFFu, &row });
            for (auto& [id, stamps] : g_tables.dayCurves)
                std::sort(stamps.begin(), stamps.end(), [](const DayStamp& a, const DayStamp& b) { return a.time < b.time; });
        }

        void ResolveColumns()
        {
            Resolve(*g_tables.data, kDataColors, g_tables.dataColors);
            Resolve(*g_tables.data, kDataFloats, g_tables.dataFloats);
            Resolve(*g_tables.data, kDataCurves, g_tables.dataCurves);
            Resolve(*g_tables.data, kDataIds, g_tables.dataIds);
            Resolve(*g_tables.params, kParamsIds, g_tables.paramsIds);
            Resolve(*g_tables.params, kParamsFloats, g_tables.paramsFloats);
            Resolve(*g_tables.params, kParamsIntegers, g_tables.paramsIntegers);
            Resolve(*g_tables.params, kParamsVectors, g_tables.paramsVectors);
            Resolve(*g_tables.skybox, kSkyboxIds, g_tables.skyboxIds);
        }

        void Load()
        {
            const Stopwatch watch;
            const bool ok = LoadTables();
            g_status.loaded = ok;
            g_status.failed = !ok;
            if (!ok)
            {
                Log::Warn("lightdb: {}", g_status.error.c_str());
                return;
            }

            IndexPoints();
            IndexZones();
            IndexDayCurves();
            ResolveColumns();
            size_t zones = 0;
            for (const auto& [map, list] : g_tables.zonesByMap) zones += list.size();
            Log::Info("lightdb: {} lights, {} data rows over {} day-curves, {} param sets, {} skyboxes, {} zone lights; "
                      "read, decoded and indexed in {:.2f} ms",
                     g_status.lights, g_status.data, static_cast<unsigned>(g_tables.dayCurves.size()),
                     g_status.params, g_status.skyboxes, static_cast<unsigned>(zones), watch.Ms());
        }
    }

    const StoreStatus& Status() { return g_status; }

    const LightTables* LoadedTables()
    {
        // An exception out of the load (memory running out while indexing) would leave the flag unset: every frame
        // would load again and throw at the client. The tables are marked failed instead, once.
        std::call_once(g_loadOnce, [] {
            guard::Contained(Load, [](const char* what) {
                g_status.loaded = false;
                g_status.failed = true;
                Log::Warn("lightdb: the lighting tables are refused ({}): the client's own lighting stays", what);
            });
        });
        return g_status.loaded ? &g_tables : nullptr;
    }
}
