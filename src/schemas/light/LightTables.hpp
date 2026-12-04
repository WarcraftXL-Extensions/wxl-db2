// SPDX-License-Identifier: GPL-3.0-or-later
// The four lighting tables, held for the session, with the indexes Evaluate walks.

#pragma once

#include "LightColumns.hpp"
#include "LightStore.hpp"

#include "catalog/Catalog.hpp"
#include "table/Db2Table.hpp"

#include <array>
#include <iterator>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wxl_db2::light
{
    /// A Light row in world space. A global light (all-zero coordinates) covers its whole map.
    struct LightPoint
    {
        uint32_t id = 0;
        uint32_t paramsId = 0;
        bool global = false;
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float falloffStart = 0.0f, falloffEnd = 0.0f;
    };

    /// One LightData row of a parameter set's day.
    struct DayStamp
    {
        uint32_t time = 0; // half-minutes
        const wdc5::Row* row = nullptr;
    };

    /// A ZoneLight: a polygon of a map (game coordinates, x and y) with a height range, lighting its inside with a Light row.
    struct ZonePolygon
    {
        uint32_t id = 0;
        uint32_t lightId = 0;
        uint32_t paramsId = 0; // the Light row's clear-weather set (0: no such Light row)
        float minZ = 0.0f, maxZ = 0.0f;
        float minX = 0.0f, maxX = 0.0f, minY = 0.0f, maxY = 0.0f; // the polygon's box
        std::vector<std::pair<float, float>> points;               // in PointOrder
    };

    template <size_t N>
    using Indices = std::array<size_t, N>;

    struct LightTables
    {
        // Held for the session: the day curves point into data's rows, and the row readers walk the others. An absent
        // skybox is an empty handle.
        catalog::Held light, data, params, skybox;
        std::unordered_map<int, std::vector<ZonePolygon>> zonesByMap; // ZoneLight rows by map (file order); absent tables: none

        std::unordered_map<int, std::vector<LightPoint>> pointsByMap;  // file order within a map
        std::unordered_map<uint32_t, std::vector<DayStamp>> dayCurves; // per LightParams id, by time

        // Column positions of LightColumns.hpp, resolved once.
        Indices<std::size(kDataColors)> dataColors{};
        Indices<std::size(kDataFloats)> dataFloats{};
        Indices<std::size(kDataCurves)> dataCurves{};
        Indices<std::size(kDataIds)> dataIds{};
        Indices<std::size(kParamsIds)> paramsIds{};
        Indices<std::size(kParamsFloats)> paramsFloats{};
        Indices<std::size(kParamsIntegers)> paramsIntegers{};
        Indices<std::size(kParamsVectors)> paramsVectors{};
        Indices<std::size(kSkyboxIds)> skyboxIds{};
    };

    /// The tables, loaded on the first call; null unless every required table decoded.
    const LightTables* LoadedTables();
}
