// SPDX-License-Identifier: GPL-3.0-or-later
// The four lighting tables, resident, with the indexes Evaluate walks.

#pragma once

#include "LightColumns.hpp"
#include "LightStore.hpp"

#include "table/Db2Table.hpp"

#include <array>
#include <iterator>
#include <unordered_map>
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

    template <size_t N>
    using Indices = std::array<size_t, N>;

    struct LightTables
    {
        Table light, data, params, skybox;
        bool skyboxLoaded = false;

        std::unordered_map<int, std::vector<LightPoint>> pointsByMap;  // file order within a map
        std::unordered_map<uint32_t, std::vector<DayStamp>> dayCurves; // per LightParams id, by time

        // Column positions of LightColumns.hpp, resolved once.
        Indices<std::size(kDataColors)> dataColors{};
        Indices<std::size(kDataFloats)> dataFloats{};
        Indices<std::size(kDataCurves)> dataCurves{};
        Indices<std::size(kDataIds)> dataIds{};
        Indices<std::size(kParamsIds)> paramsIds{};
        Indices<std::size(kParamsFloats)> paramsFloats{};
        Indices<std::size(kParamsVectors)> paramsVectors{};
        Indices<std::size(kSkyboxIds)> skyboxIds{};
    };

    /// The tables, loaded on the first call; null unless every required table decoded.
    const LightTables* LoadedTables();
}
