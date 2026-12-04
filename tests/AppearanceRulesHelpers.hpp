// SPDX-License-Identifier: GPL-3.0-or-later
// What the appearance rule tests share: the races and classes of the set, and thin readers of the rule's answers.

#pragma once

#include "Check.hpp"

#include "schemas/appearance/AppearanceStore.hpp"
#include "schemas/appearance/Rules.hpp"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace rules_test
{
    using test::Check;
    namespace app = wxl_db2::appearance;

    inline const std::vector<uint32_t> kRaces = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 32, 37};
    // The classes of the client, and the demon hunter (12): the classes a ClassMask of the retail tables names.
    inline const std::vector<uint32_t> kClasses = {1, 2, 3, 4, 5, 6, 7, 8, 9, 11};

    inline std::vector<WXL_RuledChoice> List(std::initializer_list<uint32_t> choices)
    {
        std::vector<WXL_RuledChoice> list;
        for (const uint32_t c : choices) list.push_back({0, c, {99, 99, 99, 99}});
        return list;
    }

    inline std::vector<WXL_RuledChoice> Complete(uint32_t race, uint32_t sex, uint32_t cls, const uint8_t* bytes,
                                          std::vector<WXL_RuledChoice>* given = nullptr)
    {
        WXL_RuledChoice out[64];
        const uint32_t n = app::CompleteChoices(race, sex, cls, bytes, given ? given->data() : nullptr,
                                                given ? static_cast<uint32_t>(given->size()) : 0, out, 64);
        return {out, out + std::min<uint32_t>(n, 64)};
    }

    inline std::vector<uint32_t> Offered(uint32_t race, uint32_t sex, uint32_t cls, uint32_t option, const std::vector<WXL_RuledChoice>* look)
    {
        uint32_t out[512];
        const uint32_t n = app::OfferedChoices(race, sex, cls, option, look ? look->data() : nullptr,
                                               look ? static_cast<uint32_t>(look->size()) : 0, out, 512);
        return {out, out + std::min<uint32_t>(n, 512)};
    }

    inline bool Has(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }

    inline bool HasChoice(const std::vector<WXL_RuledChoice>& list, uint32_t choice)
    {
        return std::any_of(list.begin(), list.end(), [&](const WXL_RuledChoice& e) { return e.choiceId == choice; });
    }

    inline std::vector<WXL_ChrOption> Options(uint32_t race, uint32_t sex)
    {
        std::vector<WXL_ChrOption> options;
        const uint32_t model = app::ChrModelForRace(race, sex);
        for (uint32_t i = 0; i < app::OptionCount(model); ++i)
        {
            WXL_ChrOption o{};
            if (app::OptionAt(model, i, o)) options.push_back(o);
        }
        return options;
    }

    inline std::vector<uint32_t> ChoicesOf(uint32_t option)
    {
        std::vector<uint32_t> choices;
        for (uint32_t i = 0; i < app::ChoiceCount(option); ++i)
        {
            WXL_ChrChoice c{};
            if (app::ChoiceAt(option, i, c)) choices.push_back(c.id);
        }
        return choices;
    }

    inline const char* Name(const char* text) { return text && *text ? text : "?"; }

    inline std::vector<uint8_t> LegacyValues(uint32_t race, uint32_t sex, uint32_t cls, uint32_t byte)
    {
        uint8_t v[256];
        const uint32_t n = app::LegacyValues(race, sex, cls, byte, v, 256);
        return {v, v + std::min<uint32_t>(n, 256)};
    }

    /// The looks ResolveChoices gives from the appearance bytes `domainFile` lists, held to the rule: the counts are
    /// written to `outFile` (WXL_DB2_RULES_DOMAIN, WXL_DB2_RULES_MEASURE).
    void Measure(const app::AppearanceTables& t, const char* domainFile, const char* outFile);

    /// The checks over every race, sex and class of the set, and of the counts a server's validation gives.
    void CheckEverySet();
    void CheckClassCounts();

    /// The checks of LegacyValues against its own earlier rule, and of the five bytes read backwards.
    void CheckLegacyValues(const app::AppearanceTables& t);
    void CheckBytesBackwards(const app::AppearanceTables& t);
}
