// SPDX-License-Identifier: GPL-3.0-or-later
// The lighting tables of a 12.1.7 client decoded and evaluated: Light, LightData, LightParams and LightSkybox as the
// real files hold them (the full retail files or a map's reduced export), against values read by an independent
// reader. WXL_DB2_LIGHT_ROOT: a folder holding DBFilesClient\ with the four .db2 files; WXL_DB2_LIGHT_EXPECT:
// "full" (all of retail) or "export" (the map 2706 export). Skipped without the folder.

#include "Check.hpp"
#include "schemas/light/LightStore.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#include <direct.h>
#define CHDIR _chdir
#else
#include <unistd.h>
#define CHDIR chdir
#endif

namespace
{
    using namespace test;
    namespace light = wxl_db2::light;

    bool Near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
    bool Rgb(const light::Rgb& c, uint32_t packed)
    {
        return Near(c.r, ((packed >> 16) & 0xFF) / 255.0f) && Near(c.g, ((packed >> 8) & 0xFF) / 255.0f) &&
               Near(c.b, (packed & 0xFF) / 255.0f);
    }
}

int main()
{
    const char* root = std::getenv("WXL_DB2_LIGHT_ROOT");
    const char* expect = std::getenv("WXL_DB2_LIGHT_EXPECT");
    if (!root || !*root || CHDIR(root) != 0)
    {
        std::printf("skipped: needs WXL_DB2_LIGHT_ROOT\n");
        return 77;
    }
    const bool full = expect && std::string(expect) == "full";

    // Map 2706 (Undermine): its global light, then a point light's centre, at the first stamp of each day curve (time 0).
    const float far[3] = {0.0f, 0.0f, 0.0f};
    const light::LightState global = light::Evaluate(2706, far, 0.0f);
    const light::StoreStatus& status = light::Status();
    std::printf("     %u lights, %u data rows, %u param sets, %u skyboxes%s%s\n", status.lights, status.data, status.params,
                status.skyboxes, status.error.empty() ? "" : "; ", status.error.c_str());
    Check(status.loaded && !status.failed, "Light, LightData, LightParams and LightSkybox decode");
    Check(full ? status.lights == 5364 + 12 : status.lights == 14, "the Light rows (copies included) are all read");
    Check(status.params > 1000, "LightParams read whole");
    Check(global.valid && global.lightId == 13346 && global.paramsId == 6412, "map 2706: its global light, set 6412");
    Check(Rgb(global.direct, 0x81a5ca) && Rgb(global.ambient, 0x3b506a), "set 6412 at time 0: direct and ambient colours");
    Check(Rgb(global.skyTop, 0x1c4c72) && Rgb(global.horizonAmbient, 0x374962), "set 6412 at time 0: sky top and horizon ambient");
    Check(Near(global.fogDensity, 5.0f) && Near(global.glow, 0.25f) && global.paramsFlags == 256,
          "set 6412: fog density, glow and flags (LightParams)");

    const float inside[3] = {-338.677f, 68.552f, -185.308f};   // Light 13506's game coordinates
    const light::LightState point = light::Evaluate(2706, inside, 0.0f);
    Check(point.valid && point.lightId == 13506 && point.paramsId == 6463, "at light 13506's centre: its own set 6463");
    Check(Rgb(point.direct, 0x546083) && Rgb(point.ambient, 0x6a6256) && Near(point.fogScaler, -0.01f),
          "set 6463 at time 0: direct, ambient and fog scaler");

    // The time is half-minutes in the low 16 bits (bit 16 is set on every row): stamps 0 and 600 hold the night colours,
    // 720 and 1440 the day's, and halfway between the two the colours are blended.
    const light::LightState day = light::Evaluate(2706, far, 1440.0f);
    Check(day.valid && Rgb(day.direct, 0x888888) && Rgb(day.ambient, 0x6b92ae), "set 6412 at time 1440: the day stamp");
    const light::LightState dawn = light::Evaluate(2706, far, 660.0f);
    Check(dawn.valid && Near(dawn.direct.r, (0x81 + 0x88) / 2.0f / 255.0f, 2e-3f), "set 6412 at time 660: halfway between 600 and 720");

    // One set by its id: the same as the place that selects it (set 6412 is the global light's).
    const light::LightState set = light::EvaluateSet(6412, 1440.0f);
    Check(set.valid && set.paramsId == 6412 && Rgb(set.direct, 0x888888) && Rgb(set.ambient, 0x6b92ae), "EvaluateSet 6412 at 1440: the day stamp");
    Check(Near(set.fogDensity, day.fogDensity) && Near(set.glow, day.glow), "EvaluateSet: LightParams filled as Evaluate's");
    const light::LightState wrapped = light::EvaluateSet(6412, 1440.0f + 2880.0f);
    Check(wrapped.valid && Rgb(wrapped.direct, 0x888888), "EvaluateSet: the time wraps into the day");
    Check(!light::EvaluateSet(4242424, 0.0f).valid, "EvaluateSet: an unknown set is invalid");

    const light::LightState none = light::Evaluate(99999, far, 0.0f);
    Check(!none.valid, "a map the table does not light");
    return Result();
}
