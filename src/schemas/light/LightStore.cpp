// SPDX-License-Identifier: GPL-3.0-or-later
// Picking the light for a place and time, and keeping the camera's light current each frame.

#include "LightStore.hpp"

#include "LightBlend.hpp"

#include "wxl/Listener.hpp"
#include "wxl/game/Binding.hpp"
#include "wxl/offsets/DayNight.hpp"
#include "wxl/offsets/World.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cmath>
#include <cstring>

using namespace wxl;

namespace wxl_db2::light
{
    namespace
    {
        namespace off = offsets;

        constexpr size_t kDayProgressField = 0x4; // DayNight info: the day's progress, 0..1

        /// How much a point light covers `pos`: 1 inside its falloff start, fading to 0 at its end.
        float Weight(const LightPoint& point, const float* pos)
        {
            const float dx = pos[0] - point.x, dy = pos[1] - point.y, dz = pos[2] - point.z;
            const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (d <= point.falloffStart) return 1.0f;
            if (d < point.falloffEnd && point.falloffEnd > point.falloffStart)
                return 1.0f - (d - point.falloffStart) / (point.falloffEnd - point.falloffStart);
            return 0.0f;
        }

        LightState g_current;
        int g_mapOverride = -1;
        float g_timeOverride = -1.0f;

        void RefreshCurrent()
        {
            const int liveMap = *reinterpret_cast<const int*>(off::s_mapId);
            if (liveMap < 0)
            {
                g_current = LightState{};
                return;
            }
            float pos[3];
            std::memcpy(pos, reinterpret_cast<const void*>(off::World::s_currentWorldPos), sizeof(pos));
            const float time = g_timeOverride >= 0.0f ? g_timeOverride : WorldTimeHalfMinutes();
            g_current = Evaluate(g_mapOverride >= 0 ? g_mapOverride : liveMap, pos, time);
        }
    }

    LightState Evaluate(int mapId, const float* worldPos, float timeHalfMinutes)
    {
        LightState out;
        const LightTables* tables = LoadedTables();
        if (!tables || mapId < 0) return out;
        const auto points = tables->pointsByMap.find(mapId);
        if (points == tables->pointsByMap.end()) return out;

        // The strongest point light, and the map's global light.
        const LightPoint* best = nullptr;
        const LightPoint* global = nullptr;
        float bestWeight = 0.0f;
        for (const LightPoint& point : points->second)
        {
            if (point.global)
            {
                global = &point;
                continue;
            }
            const float w = Weight(point, worldPos);
            if (w > bestWeight)
            {
                bestWeight = w;
                best = &point;
            }
        }

        const float time = std::fmod(std::fmax(timeHalfMinutes, 0.0f), kDayHalfMinutes);
        if (bestWeight >= 1.0f || (bestWeight > 0.0f && !global))
        {
            if (!EvaluateParams(*tables, best->paramsId, time, out)) return out;
            out.lightId = best->id;
        }
        else if (bestWeight > 0.0f)
        {
            // Inside a falloff ring: the point light fades in over the global one.
            if (!EvaluateParams(*tables, global->paramsId, time, out)) return out;
            out.lightId = global->id;
            LightState zone;
            if (EvaluateParams(*tables, best->paramsId, time, zone))
            {
                LerpState(out, zone, bestWeight);
                if (bestWeight >= 0.5f)
                {
                    out.lightId = best->id;
                    out.paramsId = best->paramsId;
                }
            }
        }
        else if (global)
        {
            if (!EvaluateParams(*tables, global->paramsId, time, out)) return out;
            out.lightId = global->id;
        }
        else
        {
            return out;
        }

        FillFromParams(*tables, out);
        out.valid = true;
        return out;
    }

    LightState EvaluateSet(uint32_t paramsId, float timeHalfMinutes)
    {
        LightState out;
        const LightTables* tables = LoadedTables();
        if (!tables) return out;
        const float time = std::fmod(std::fmax(timeHalfMinutes, 0.0f), kDayHalfMinutes);
        if (!EvaluateParams(*tables, paramsId, time, out)) return out;
        FillFromParams(*tables, out);
        out.valid = true;
        return out;
    }

    float WorldTimeHalfMinutes()
    {
        const auto* info = reinterpret_cast<const uint8_t*>(game::Native<off::DayNight::GetInfoFn>(off::DayNight::GetInfo)());
        if (!info) return 0.0f;
        float progress = 0.0f;
        std::memcpy(&progress, info + kDayProgressField, sizeof(progress));
        return progress * kDayHalfMinutes;
    }

    const LightState& Current() { return g_current; }

    void SetMapOverride(int mapId) { g_mapOverride = mapId; }
    int MapOverride() { return g_mapOverride; }
    void SetTimeOverride(float timeHalfMinutes) { g_timeOverride = timeHalfMinutes; }
    float TimeOverride() { return g_timeOverride; }

    void InstallRefresh() { On<Frame>([] { RefreshCurrent(); }); }
}
