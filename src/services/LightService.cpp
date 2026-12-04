// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.light: the lighting tables' answer for a place and time, and for the camera this frame.

#include "Services.hpp"

#include "Guard.hpp"
#include "api/LightApi.h"
#include "schemas/light/LightStore.hpp"

#include "api/Services.hpp"

#include <algorithm>
#include <vector>

using namespace wxl;

namespace wxl_db2
{
    namespace
    {
        WXL_LightRgb ToC(const light::Rgb& c) { return { c.r, c.g, c.b }; }

        template <size_t N>
        void CopyArray(const float (&in)[N], float (&out)[N])
        {
            std::copy(std::begin(in), std::end(in), out);
        }

        void ToC(const light::LightState& in, WXL_LightState& out)
        {
            out = WXL_LightState{};
            out.valid = in.valid ? 1 : 0;
            out.lightId = in.lightId;
            out.paramsId = in.paramsId;

            out.direct = ToC(in.direct);
            out.ambient = ToC(in.ambient);
            out.skyTop = ToC(in.skyTop);
            out.skyMiddle = ToC(in.skyMiddle);
            out.skyBand1 = ToC(in.skyBand1);
            out.skyBand2 = ToC(in.skyBand2);
            out.skySmog = ToC(in.skySmog);
            out.skyFog = ToC(in.skyFog);
            out.sunColor = ToC(in.sunColor);
            out.cloudSunColor = ToC(in.cloudSunColor);
            out.cloudEmissive = ToC(in.cloudEmissive);
            out.cloudLayer1Ambient = ToC(in.cloudLayer1Ambient);
            out.cloudLayer2Ambient = ToC(in.cloudLayer2Ambient);
            out.oceanClose = ToC(in.oceanClose);
            out.oceanFar = ToC(in.oceanFar);
            out.riverClose = ToC(in.riverClose);
            out.riverFar = ToC(in.riverFar);
            out.horizonAmbient = ToC(in.horizonAmbient);
            out.groundAmbient = ToC(in.groundAmbient);
            out.endFogColor = ToC(in.endFogColor);
            out.sunFogColor = ToC(in.sunFogColor);
            out.fogHeightColor = ToC(in.fogHeightColor);
            out.endFogHeightColor = ToC(in.endFogHeightColor);

            out.shadowOpacity = in.shadowOpacity;
            out.fogEnd = in.fogEnd;
            out.fogScaler = in.fogScaler;
            out.fogDensity = in.fogDensity;
            out.fogHeight = in.fogHeight;
            out.fogHeightScaler = in.fogHeightScaler;
            out.fogHeightDensity = in.fogHeightDensity;
            out.fogZScalar = in.fogZScalar;
            out.mainFogStartDist = in.mainFogStartDist;
            out.mainFogEndDist = in.mainFogEndDist;
            out.sunFogAngle = in.sunFogAngle;
            out.sunFogStrength = in.sunFogStrength;
            out.cloudDensity = in.cloudDensity;
            out.endFogColorDistance = in.endFogColorDistance;
            out.fogStartOffset = in.fogStartOffset;
            CopyArray(in.fogHeightCoefficients, out.fogHeightCoefficients);
            CopyArray(in.mainFogCoefficients, out.mainFogCoefficients);
            CopyArray(in.heightDensityFogCoeff, out.heightDensityFogCoeff);
            out.colorGradingFdid = in.colorGradingFdid;
            out.darkerColorGradingFdid = in.darkerColorGradingFdid;

            out.lightSkyboxId = in.lightSkyboxId;
            out.cloudTypeId = in.cloudTypeId;
            out.paramsFlags = in.paramsFlags;
            out.glow = in.glow;
            out.highlightSky = in.highlightSky;
            out.waterShallowAlpha = in.waterShallowAlpha;
            out.waterDeepAlpha = in.waterDeepAlpha;
            out.oceanShallowAlpha = in.oceanShallowAlpha;
            out.oceanDeepAlpha = in.oceanDeepAlpha;
            out.sunPolar = in.sunPolar;
            out.sunAzimuth = in.sunAzimuth;
            out.sunAttenuationStart = in.sunAttenuationStart;
            out.sunAttenuationEnd = in.sunAttenuationEnd;
            CopyArray(in.overrideSunPosition, out.overrideSunPosition);
            CopyArray(in.overrideCelestialSphere, out.overrideCelestialSphere);

            out.skyboxFdid = in.skyboxFdid;
            out.celestialSkyboxFdid = in.celestialSkyboxFdid;
            out.skyboxFlags = in.skyboxFlags;
        }

        int __cdecl StatusLoaded() { return light::Status().loaded ? 1 : 0; }
        int __cdecl StatusFailed() { return light::Status().failed ? 1 : 0; }
        const char* __cdecl StatusError() { return light::Status().error.c_str(); }

        void __cdecl StatusCounts(uint32_t* lights, uint32_t* data, uint32_t* params, uint32_t* skyboxes)
        {
            const light::StoreStatus& s = light::Status();
            if (lights) *lights = s.lights;
            if (data) *data = s.data;
            if (params) *params = s.params;
            if (skyboxes) *skyboxes = s.skyboxes;
        }

        int __cdecl Evaluate(int mapId, const float worldPos[3], float timeHalfMinutes, WXL_LightState* out)
        {
            if (!out) return 0;
            const light::LightState state = light::Evaluate(mapId, worldPos, timeHalfMinutes);
            ToC(state, *out);
            return state.valid ? 1 : 0;
        }

        int __cdecl Current(WXL_LightState* out)
        {
            if (!out) return 0;
            const light::LightState& state = light::Current();
            ToC(state, *out);
            return state.valid ? 1 : 0;
        }

        int __cdecl EvaluateParams(uint32_t paramsId, float timeHalfMinutes, WXL_LightState* out)
        {
            if (!out) return 0;
            const light::LightState state = light::EvaluateSet(paramsId, timeHalfMinutes);
            ToC(state, *out);
            return state.valid ? 1 : 0;
        }

        uint32_t __cdecl ZoneLightsAt(int mapId, const float worldPos[3], float margin, WXL_ZoneLightHit* out, uint32_t max)
        {
            if (!worldPos || !out || !max) return 0;
            std::vector<light::ZoneHit> hits(max);
            const uint32_t count = light::ZoneLightsAt(mapId, worldPos, margin, hits.data(), max);
            for (uint32_t i = 0; i < count; ++i)
                out[i] = { hits[i].zoneId, hits[i].lightId, hits[i].paramsId, hits[i].depth };
            return count;
        }

        uint32_t __cdecl ZoneLightIds(int mapId, uint32_t* out, uint32_t max) { return light::ZoneLightIds(mapId, out, max); }

        void __cdecl SetMapOverride(int mapId) { light::SetMapOverride(mapId); }
        int __cdecl MapOverride() { return light::MapOverride(); }
        void __cdecl SetTimeOverride(float timeHalfMinutes) { light::SetTimeOverride(timeHalfMinutes); }
        float __cdecl TimeOverride() { return light::TimeOverride(); }
        float __cdecl WorldTimeHalfMinutes() { return light::WorldTimeHalfMinutes(); }

        const WXL_LightApi g_api = {
            sizeof(WXL_LightApi), WXL_LIGHT_API_VERSION,
            WXL_DB2_ENTRY(StatusLoaded), WXL_DB2_ENTRY(StatusFailed), WXL_DB2_ENTRY(StatusError),
            WXL_DB2_ENTRY(StatusCounts), WXL_DB2_ENTRY(Evaluate), WXL_DB2_ENTRY(Current),
            WXL_DB2_ENTRY(SetMapOverride), WXL_DB2_ENTRY(MapOverride), WXL_DB2_ENTRY(SetTimeOverride),
            WXL_DB2_ENTRY(TimeOverride), WXL_DB2_ENTRY(WorldTimeHalfMinutes), WXL_DB2_ENTRY(EvaluateParams),
            WXL_DB2_ENTRY(ZoneLightsAt), WXL_DB2_ENTRY(ZoneLightIds),
        };
    }

    void PublishLight() { Publish<WXL_LightApi>(&g_api); }
}
