// SPDX-License-Identifier: GPL-3.0-or-later
// Light, LightData, LightParams and LightSkybox: declarations, loading and indexing.

#include "LightTables.hpp"

#include "wxl/Log.hpp"

#include <algorithm>
#include <bit>
#include <mutex>

using namespace wxl;

namespace wxl_db2::light
{
    namespace
    {
        // Every physical field is declared, in file order, unknown ones included: the decoder checks
        // the count against the file.
        constexpr Field kLightFields[] = {
            { "GameCoords", 3 }, { "GameFalloffStart" }, { "GameFalloffEnd" },
            { "ContinentID" }, { "LightParamsID", 8 },
        };

        // 12.1.7: ID inline, then the LightParams set it belongs to and its time (half-minutes in the low 16 bits).
        // Fields 45 to 59 are columns of this build no consumer reads, kept so the count checks against the file.
        constexpr Field kLightDataFields[] = {
            { "ID" }, { "LightParamID" },
            { "Time" },
            { "DirectColor" }, { "AmbientColor" },
            { "SkyTopColor" }, { "SkyMiddleColor" }, { "SkyBand1Color" }, { "SkyBand2Color" },
            { "SkySmogColor" }, { "SkyFogColor" },
            { "SunColor" }, { "CloudSunColor" }, { "CloudEmissiveColor" },
            { "CloudLayer1AmbientColor" }, { "CloudLayer2AmbientColor" },
            { "OceanCloseColor" }, { "OceanFarColor" }, { "RiverCloseColor" }, { "RiverFarColor" },
            { "ShadowOpacity" }, // a packed grey, as the 3.3.5 band 8
            { "FogEnd" }, { "FogScaler" }, { "FogDensity" },
            { "FogHeight" }, { "FogHeightScaler" }, { "FogHeightDensity" }, { "FogZScalar" },
            { "MainFogStartDist" }, { "MainFogEndDist" },
            { "SunFogAngle" }, { "CloudDensity" },
            { "ColorGradingFileDataID" }, { "DarkerColorGradingFileDataID" },
            { "HorizonAmbientColor" }, { "GroundAmbientColor" },
            { "EndFogColor" }, { "EndFogColorDistance" }, { "FogStartOffset" },
            { "SunFogColor" }, { "SunFogStrength" },
            { "FogHeightColor" }, { "EndFogHeightColor" },
            { "Field_10_0_0_44649_042" }, { "Field_12_0_0_63854_043" },
            { "Unknown045" }, { "Unknown046" }, { "Unknown047" }, { "Unknown048" }, { "Unknown049" },
            { "Unknown050" }, { "Unknown051" }, { "Unknown052" }, { "Unknown053" }, { "Unknown054" },
            { "Unknown055" }, { "Unknown056" }, { "Unknown057" }, { "Unknown058" }, { "Unknown059" },
            { "FogHeightCoefficients", 4 }, { "MainFogCoefficients", 4 },
            { "HeightDensityFogCoeff", 4 },
        };

        constexpr Relation kLightDataRelations[] = {
            { "LightParamID", RelationSource::Field, "LightParamID", 0, "lightparams" },
        };

        // 12.1.7: 39 fields, the id in the id list. Fields 16 to 38 are columns no consumer reads.
        constexpr Field kLightParamsFields[] = {
            { "OverrideCelestialSphere", 3 }, { "OverrideSunPosition", 3 },
            { "HighlightSky" }, { "LightSkyboxID" }, { "CloudTypeID" }, { "Glow" },
            { "WaterShallowAlpha" }, { "WaterDeepAlpha" }, { "OceanShallowAlpha" }, { "OceanDeepAlpha" },
            { "Flags" }, { "SsaoSettingsID" },
            { "SunPolar" }, { "SunAzimuth" }, { "SunAttenuationStart" }, { "SunAttenuationEnd" },
            { "Unknown016" }, { "Unknown017" }, { "Unknown018" }, { "Unknown019" }, { "Unknown020" },
            { "Unknown021" }, { "Unknown022" }, { "Unknown023" }, { "Unknown024" }, { "Unknown025" },
            { "Unknown026" }, { "Unknown027" }, { "Unknown028" }, { "Unknown029" }, { "Unknown030" },
            { "Unknown031" }, { "Unknown032" }, { "Unknown033" }, { "Unknown034" }, { "Unknown035" },
            { "Unknown036" }, { "Unknown037" }, { "Unknown038" },
        };

        constexpr Field kLightSkyboxFields[] = {
            { "Name" }, { "Flags" }, { "SkyboxFileDataID" }, { "CelestialSkyboxFileDataID" },
        };

        constexpr Definition kDefinitions[] = {
            { "light", "light.db2", 0, kLightFields },
            { "lightdata", "lightdata.db2", 0, kLightDataFields, kLightDataRelations },
            { "lightparams", "lightparams.db2", 0, kLightParamsFields },
            { "lightskybox", "lightskybox.db2", 0, kLightSkyboxFields, {}, false },
        };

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

        bool LoadTables()
        {
            struct Slot
            {
                Table* table;
                uint32_t* count;
            };
            const Slot slots[] = {
                { &g_tables.light, &g_status.lights },
                { &g_tables.data, &g_status.data },
                { &g_tables.params, &g_status.params },
                { &g_tables.skybox, &g_status.skyboxes },
            };
            bool requiredOk = true;
            for (size_t i = 0; i < std::size(slots); ++i)
            {
                const Definition& definition = kDefinitions[i];
                std::string tableError;
                const bool ok = slots[i].table->Load(definition, &tableError);
                if (ok) *slots[i].count = static_cast<uint32_t>(slots[i].table->Rows().size());
                if (!definition.required)
                {
                    g_tables.skyboxLoaded = ok;
                    continue;
                }
                if (ok) continue;
                requiredOk = false;
                if (!g_status.error.empty()) g_status.error += " | ";
                g_status.error += std::string(definition.name) + ": " + tableError;
            }
            return requiredOk;
        }

        void IndexPoints()
        {
            const Table& t = g_tables.light;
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

        void IndexDayCurves()
        {
            const Table& t = g_tables.data;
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
            Resolve(g_tables.data, kDataColors, g_tables.dataColors);
            Resolve(g_tables.data, kDataFloats, g_tables.dataFloats);
            Resolve(g_tables.data, kDataCurves, g_tables.dataCurves);
            Resolve(g_tables.data, kDataIds, g_tables.dataIds);
            Resolve(g_tables.params, kParamsIds, g_tables.paramsIds);
            Resolve(g_tables.params, kParamsFloats, g_tables.paramsFloats);
            Resolve(g_tables.params, kParamsVectors, g_tables.paramsVectors);
            Resolve(g_tables.skybox, kSkyboxIds, g_tables.skyboxIds);
        }

        void Load()
        {
            std::string error;
            if (!ValidateDefinitions(kDefinitions, &error))
            {
                g_status.failed = true;
                g_status.error = error;
                Log::Warn("lightdb: {}", error.c_str());
                return;
            }
            const bool ok = LoadTables();
            g_status.loaded = ok;
            g_status.failed = !ok;
            if (!ok)
            {
                Log::Warn("lightdb: {}", g_status.error.c_str());
                return;
            }

            IndexPoints();
            IndexDayCurves();
            ResolveColumns();
            Log::Info("lightdb: {} lights, {} data rows over {} day-curves, {} param sets, {} skyboxes",
                     g_status.lights, g_status.data, static_cast<unsigned>(g_tables.dayCurves.size()),
                     g_status.params, g_status.skyboxes);
        }
    }

    const StoreStatus& Status() { return g_status; }

    const LightTables* LoadedTables()
    {
        std::call_once(g_loadOnce, Load);
        return g_status.loaded ? &g_tables : nullptr;
    }
}
