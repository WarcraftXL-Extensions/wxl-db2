// SPDX-License-Identifier: GPL-3.0-or-later
// The client's Light, LightParams and LightSkybox joined to the retail Light.db2, LightParams.db2 and LightSkybox.db2,
// when the archives hold them: the client's own rows kept, the retail rows of the ids its files lack added.
//
// The client's rows win: a retail row joins only where the client's table lacks its id. A retail Light row joins only on
// a map the client's Light table lights none of (a retail map): on its own maps the client's lights stay the lights.
// A joined Light row that a retail zone light names is lit by that light's polygon, not by its own sphere: its falloffs
// are emptied, as Evaluate (wxl.light) leaves such a sphere out.
//
// The join runs after the client's TransformLights (InitLights, the end of ClientDBInitialize 0x00634E00), not in the
// tables' loads: that function rewrites every record of Light in place, from the table coordinates of Light.dbc to game
// coordinates, so a retail row (whose GameCoords and falloffs are game coordinates already) given to the table before it
// would be transformed a second time. LightParams and LightSkybox are not touched by it; they join at the same point,
// which keeps the three tables in step (a retail Light row names LightParams sets, a set a LightSkybox row).

#pragma once

#include "table/Db2Table.hpp"
#include "tables/LightRecords.hpp"
#include "tables/NativeTable.hpp"

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace wxl_db2::tables
{
    /// Whether the retail rows join the client's tables (Db2Settings::RetailLights). Set before the client starts.
    void SetRetailLights(bool on);

    /// A retail Light row: game coordinates and falloffs in yards (all three coordinates 0: the map's global light), the
    /// eight LightParams sets (0 none).
    struct RetailLight
    {
        uint32_t id = 0;
        int32_t map = 0;
        float position[3] = {};
        float falloffStart = 0.0f, falloffEnd = 0.0f;
        uint32_t params[8] = {};
    };

    /// A retail LightParams row's columns the client's record holds; the integers raw.
    struct RetailLightParams
    {
        uint32_t id = 0;
        uint32_t highlightSky = 0, skyboxId = 0;
        float glow = 0.0f;
        float waterShallowAlpha = 0.0f, waterDeepAlpha = 0.0f, oceanShallowAlpha = 0.0f, oceanDeepAlpha = 0.0f;
    };

    /// A retail LightSkybox row: `name` is its table's text, often a label, not a path; the model is the one
    /// SkyboxFileDataID names.
    struct RetailSkybox
    {
        uint32_t id = 0;
        std::string name;
        uint32_t flags = 0, fileDataId = 0;
    };

    /// The retail rows in file order (copies included), and the Light ids the retail zone lights name.
    struct RetailLights
    {
        std::vector<RetailLight> lights;
        std::vector<RetailLightParams> params;
        std::vector<RetailSkybox> skyboxes;
        std::unordered_set<uint32_t> zoneLightIds;   // zone lights with a polygon (three points or more)
        uint32_t unkeyed = 0;                        // rows of id 0 (sections under an encryption key), left out
    };

    /// Reads the rows by field name from the decoded tables. An absent optional table (skyboxes, zone lights) is a table
    /// of no row.
    void ReadRetailLights(const Table& light, const Table& params, const Table& skybox, const Table& zoneLight,
                          const Table& zonePoint, RetailLights& out);

    /// The ids the client's own tables hold, and the maps its Light table lights.
    struct ClientLightIds
    {
        std::unordered_set<int32_t> lights, maps, params, skyboxes;
    };

    /// A retail skybox the client's table is given: the model's path and where it came from.
    struct PlannedSkybox
    {
        client::LightSkyboxRec record{};   // the name stays null: the path is the text the join packs
        std::string path;
        bool fromFileDataId = false;    // the path is the one the FileDataID's name gives; else the row's own name
    };

    /// Which retail rows join the client's tables, in the client's record layout.
    struct LightPlan
    {
        std::vector<client::LightRec> lights;
        std::vector<client::LightParamsRec> params;
        std::vector<PlannedSkybox> skyboxes;
        std::vector<int32_t> maps;             // the maps the joined Light rows light, sorted
        uint32_t lightsOnClientMaps = 0;       // retail rows of a map the client's table already lights: left out
        uint32_t lightsShadowed = 0;           // retail rows of an id the client's table holds (or a row before them): left out
        uint32_t spheresEmptied = 0;           // joined rows a zone light names: falloffs 0
        uint32_t paramsShadowed = 0;           // the client's own row of that id kept
        uint32_t skyboxesShadowed = 0;
        uint32_t skyboxesUnnamed = 0;          // no path for the model: left out (the sets naming it draw no skybox)
    };

    /// A FileDataID's path, or null.
    using NameFn = const char* (*)(uint32_t fileDataId);

    /// Whether a name is a model's path (the client opens .m2, and .mdx / .mdl as .m2).
    bool IsModelPath(const char* name);

    /// The rows the client's tables are given: Light rows of an id the client lacks on a map its table lights none of,
    /// every LightParams and LightSkybox row of an id it lacks. A Light row a retail zone light names has its falloffs
    /// emptied (under the 3 yards below which DoAreaLights, Wow.exe 0x007F1360, skips a sphere while zone lights are on):
    /// its polygon lights its place, so the sphere does not light it a second time. The cloud type is 0 (retail's cloud
    /// ids are not the client's). A skybox's model is the path `name` gives its FileDataID, else its own name when that is
    /// a model's path; none: left out.
    LightPlan PlanLightRows(const RetailLights& retail, const ClientLightIds& client, NameFn name);

    /// The three tables, in the order of LightTableReport().
    enum class LightTable : uint8_t
    {
        Light,
        LightParams,
        LightSkybox,
        Count,
    };

    /// The three client tables (their WowClientDB<T> objects) joined to the retail rows. `name` gives a FileDataID's path
    /// (names::Name for the client). The client's rows, their bytes and strings stay as it loaded them.
    void JoinLightTables(void* lightDb, void* paramsDb, void* skyboxDb, NameFn name);

    /// JoinLightTables on the client's own three tables, once: the follow of TransformLights.
    void JoinClientLights();

    /// What the last join did to a table, and the plan it joined.
    const Report& LightTableReport(LightTable table);
    const LightPlan& LastLightPlan();

    /// Where the join's lines go; none by default.
    void SetLightLog(LogFn log);
}
