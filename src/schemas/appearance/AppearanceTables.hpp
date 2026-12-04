// SPDX-License-Identifier: GPL-3.0-or-later
// The character and creature appearance tables, resident, with the fan-out indexes the lookups use.

#pragma once

#include "AppearanceStore.hpp"

#include "catalog/Catalog.hpp"
#include "table/Db2Table.hpp"

#include <unordered_map>
#include <vector>

namespace wxl_db2::appearance
{
    using RowList = std::vector<const wdc5::Row*>;
    using RowIndex = std::unordered_map<uint32_t, RowList>;

    /// A ChrCustomizationReq as the rule of who may take a choice reads it (Rules.cpp).
    struct ReqRule
    {
        uint32_t reqType = 0;
        uint32_t classMask = 0; // 0: no class asked; else a class's bit is 1 << (class - 1)
        uint64_t raceMask = 0;  // RaceMasks[0] | RaceMasks[1] << 32; 0 and all ones: no race asked
        bool earned = false;    // an achievement, a quest or an item appearance is asked
        /// The choices it needs (ChrCustomizationReqChoice), grouped by the option of the needed choice: one of
        /// each group is asked.
        struct Need
        {
            uint32_t optionId = 0;
            std::vector<uint32_t> choices;
        };
        std::vector<Need> needs;
    };

    /// The columns of an option and of a choice the rule reads.
    struct OptionRule
    {
        uint32_t chrModel = 0, requirement = 0;
    };
    struct ChoiceRule
    {
        uint32_t option = 0, requirement = 0;
    };

    struct AppearanceTables
    {
        // Held for the session: the lookups read the rows through the handles, and the indexes point into them.
        catalog::Held raceModel, chrModel, option, choice, element, geoset, skinnedModel;
        catalog::Held material, textureLayer, displayInfo, modelData, creatureGeoset;
        catalog::Held textureLayout, textureSection;
        catalog::Held req, reqChoice, conversion; // optional: empty when the set has none
        catalog::Held displayOption;              // optional: CreatureDisplayInfoOption
        catalog::Held boneSet, itemGeoModify, condModel; // optional: the targets of a choice's other elements
        catalog::Held races;                             // ChrRaces, read as optional: a race's bit (PlayableRaceBit)

        std::unordered_map<uint64_t, uint32_t> modelByRaceSex; // RaceSexKey -> ChrModel id
        RowIndex elementsByChoice;
        RowIndex layersByLayout;
        RowIndex geosetsByDisplay;
        RowIndex sectionsByLayout;
        RowIndex optionsByModel;   // sorted by OrderIndex, then id
        RowIndex choicesByOption;  // sorted by OrderIndex, then id
        std::unordered_map<uint32_t, std::vector<uint32_t>> reqChoicesByReq; // ChrCustomizationReq -> the choices it needs (any of)
        std::unordered_map<uint64_t, RowList> conversionsByKey;              // ConversionKey -> conversion rows
        std::unordered_map<uint32_t, std::vector<uint32_t>> choicesByExtra;  // CreatureDisplayInfoExtra -> its choices, by row id
        struct ChrModelOf
        {
            uint32_t chrModel, race, sex;
        };
        std::unordered_map<uint32_t, ChrModelOf> chrModelByCreatureModel;    // CreatureModelData id -> its ChrModel

        // Who may take a choice (Rules.cpp): the requirement rows, and each option's and choice's own columns. A
        // choice whose option has no row is not listed: it is no choice of any option.
        std::unordered_map<uint32_t, ReqRule> reqRules;
        std::unordered_map<uint32_t, OptionRule> optionRules;
        std::unordered_map<uint32_t, ChoiceRule> choiceRules;
        std::unordered_map<uint32_t, uint8_t> raceBits; // race -> ChrRaces.PlayableRaceBit, where it is 0 to 31
    };

    constexpr uint64_t ConversionKey(uint32_t race, uint32_t sex, uint32_t option, uint32_t data)
    {
        return (static_cast<uint64_t>(race & 0xFFFF) << 32) | ((sex & 0xFF) << 24) | ((option & 0xFF) << 16) | (data & 0xFFFF);
    }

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
