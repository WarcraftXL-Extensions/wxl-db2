// SPDX-License-Identifier: GPL-3.0-or-later
// The character and creature appearance tables, resident, with the fan-out indexes the lookups use.

#pragma once

#include "AppearanceStore.hpp"

#include "table/Db2Table.hpp"

#include <unordered_map>
#include <vector>

namespace wxl_db2::appearance
{
    using RowList = std::vector<const wdc5::Row*>;
    using RowIndex = std::unordered_map<uint32_t, RowList>;

    struct AppearanceTables
    {
        Table raceModel, chrModel, option, choice, element, geoset, skinnedModel;
        Table material, textureLayer, displayInfo, modelData, creatureGeoset;
        Table textureLayout, textureSection;

        std::unordered_map<uint64_t, uint32_t> modelByRaceSex; // RaceSexKey -> ChrModel id
        RowIndex elementsByChoice;
        RowIndex layersByLayout;
        RowIndex geosetsByDisplay;
        RowIndex sectionsByLayout;
        RowIndex optionsByModel;   // sorted by OrderIndex, then id
        RowIndex choicesByOption;  // sorted by OrderIndex, then id
    };

    constexpr uint64_t RaceSexKey(uint32_t race, uint32_t sex) { return (static_cast<uint64_t>(race) << 32) | sex; }

    /// The tables, loaded on the first call; null unless every table decoded.
    const AppearanceTables* LoadedTables();

    /// The rows `index` lists under `key`; null when none.
    inline const RowList* RowsOf(const RowIndex& index, uint32_t key)
    {
        const auto it = index.find(key);
        return it == index.end() ? nullptr : &it->second;
    }
}
