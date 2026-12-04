// SPDX-License-Identifier: GPL-3.0-or-later
// LegacyValues against its own earlier rule, and the five appearance bytes read backwards from their choices.

#include "AppearanceRulesHelpers.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <vector>

namespace rules_test
{
    namespace
    {
    /// LegacyValues by its own earlier rule, from the tables themselves: a value is open when each option its rows
    /// name has a choice of no requirement row, or of one with ReqType bit 0, the class in its ClassMask (0 and -1:
    /// every class; no class: a warrior) and neither achievement, quest nor item.
    std::vector<uint8_t> LegacyValuesOwnRule(const app::AppearanceTables& t, uint32_t race, uint32_t sex, uint32_t cls, uint32_t byte)
    {
        std::vector<uint8_t> values;
        const uint32_t model = app::ModelOf(t, race, sex);
        if (!model) return values;
        for (uint32_t data = 0; data < 256; ++data)
        {
            const auto it = t.conversionsByKey.find(app::ConversionKey(race, sex, byte + 1, data));
            if (it == t.conversionsByKey.end()) continue;
            std::map<uint32_t, bool> open;
            for (const wxl_db2::wdc5::Row* row : it->second)
            {
                const wxl_db2::wdc5::Row* choice = t.choice->Find(t.conversion->Value(*row, "ChrCustomizationChoiceID"));
                if (!choice) continue;
                const uint32_t of = t.choice->Value(*choice, "ChrCustomizationOptionID");
                const wxl_db2::wdc5::Row* option = of ? t.option->Find(of) : nullptr;
                if (!option || t.option->Value(*option, "ChrModelID") != model) continue;
                const uint32_t reqId = t.choice->Value(*choice, "ChrCustomizationReqID");
                const wxl_db2::wdc5::Row* req = reqId ? t.req->Find(reqId) : nullptr;
                bool ok = true;
                if (req)
                {
                    const uint32_t classes = t.req->Value(*req, "ClassMask");
                    ok = (t.req->Value(*req, "ReqType") & 1) &&
                         (!classes || classes == 0xFFFFFFFFu || (classes & (1u << ((cls ? cls : 1) - 1)))) &&
                         !t.req->Value(*req, "ReqAchievementID") && !t.req->Value(*req, "ReqQuestID") &&
                         !t.req->Value(*req, "ReqItemModifiedAppearanceID");
                }
                open[of] = open[of] || ok;
            }
            if (open.empty() || std::any_of(open.begin(), open.end(), [](const auto& o) { return !o.second; })) continue;
            values.push_back(static_cast<uint8_t>(data));
        }
        return values;
    }
    }

    // ---- LegacyValues as before the rule was one (its own rule, from the tables), every race, sex, class and byte.
    void CheckLegacyValues(const app::AppearanceTables& t)
    {
        uint32_t asked = 0, different = 0, values = 0;
        for (const uint32_t race : kRaces)
            for (uint32_t sex = 0; sex < 2; ++sex)
                for (uint32_t cls = 0; cls <= 12; ++cls)
                    for (uint32_t byte = 0; byte < 5; ++byte)
                    {
                        const std::vector<uint8_t> now = LegacyValues(race, sex, cls, byte), before = LegacyValuesOwnRule(t, race, sex, cls, byte);
                        ++asked;
                        values += static_cast<uint32_t>(now.size());
                        if (now != before)
                        {
                            if (!different++) std::printf("  LegacyValues differs: race %u sex %u class %u byte %u\n", race, sex, cls, byte);
                        }
                    }
        std::printf("LegacyValues: %u bytes asked, %u values in all, %u answers different from its own rule\n", asked, values, different);
        Check(asked > 0 && different == 0, "LegacyValues answers as it did before the rule was one");
    }

    // ---- The five bytes read backwards: the choices a value of a byte names give that byte's choices back.
    void CheckBytesBackwards(const app::AppearanceTables& t)
    {
        uint32_t asked = 0, notExact = 0, lost = 0;
        for (const uint32_t race : kRaces)
            for (uint32_t sex = 0; sex < 2; ++sex)
            {
                const uint32_t model = app::ChrModelForRace(race, sex);
                const app::RowList* options = model ? app::RowsOf(t.optionsByModel, model) : nullptr;
                if (!options) continue;
                for (const uint32_t cls : {1u, 6u})
                {
                    uint8_t base[5] = {};
                    for (uint32_t b = 0; b < 5; ++b)
                        if (const std::vector<uint8_t> values = LegacyValues(race, sex, cls, b); !values.empty()) base[b] = values[0];
                    for (uint32_t byte = 0; byte < 5; ++byte)
                        for (const uint8_t value : LegacyValues(race, sex, cls, byte))
                        {
                            uint8_t bytes[5] = {base[0], base[1], base[2], base[3], base[4]};
                            bytes[byte] = value;
                            std::unordered_map<uint32_t, uint32_t> named;
                            app::ChoicesOfBytes(t, race, sex, bytes, *options, named);
                            std::vector<uint32_t> ids;
                            for (const auto& [option, choice] : named) ids.push_back(choice);
                            WXL_LegacyLook back{};
                            ++asked;
                            if (!app::LegacyBytesForChoices(race, sex, cls, ids.data(), static_cast<uint32_t>(ids.size()), back))
                            {
                                ++lost;
                                continue;
                            }
                            // The bytes found name the same choices (two values may name the same ones).
                            std::unordered_map<uint32_t, uint32_t> again;
                            app::ChoicesOfBytes(t, race, sex, back.bytes, *options, again);
                            if (again != named || back.matchedOptions != back.namedOptions)
                            {
                                if (!notExact++)
                                    std::printf("  bytes %u,%u,%u,%u,%u of race %u sex %u class %u come back %u,%u,%u,%u,%u (%u of %u options)\n",
                                                bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], race, sex, cls, back.bytes[0], back.bytes[1],
                                                back.bytes[2], back.bytes[3], back.bytes[4], back.matchedOptions, back.namedOptions);
                            }
                        }
                }
            }
        std::printf("bytes read backwards: %u looks of the bytes' own choices, %u not given back, %u without an answer\n", asked, notExact, lost);
        Check(asked > 0 && notExact == 0 && lost == 0, "the choices the bytes name give bytes that name them");

        // A new goblin's first look, and a look of a skin no value of the skin byte names: the nearest value.
        WXL_LegacyLook look{};
        const std::vector<WXL_RuledChoice> first = Complete(9, 0, 1, nullptr);
        std::vector<uint32_t> ids;
        for (const WXL_RuledChoice& e : first) ids.push_back(e.choiceId);
        Check(app::LegacyBytesForChoices(9, 0, 1, ids.data(), static_cast<uint32_t>(ids.size()), look), "a goblin's first look has bytes");
        std::printf("a new goblin man: bytes %u,%u,%u,%u,%u exact %u,%u,%u,%u,%u; %u of the %u options the bytes name are the look's\n",
                    look.bytes[0], look.bytes[1], look.bytes[2], look.bytes[3], look.bytes[4], look.exact[0], look.exact[1], look.exact[2],
                    look.exact[3], look.exact[4], look.matchedOptions, look.namedOptions);
        WXL_ChrChoiceInfo skin{};
        app::ChoiceInfo(1426, skin);
        uint32_t unnamed = 0;
        for (const uint32_t c : Offered(9, 0, 1, skin.optionId, nullptr))
        {
            bool namedByAValue = false;
            for (const uint8_t value : LegacyValues(9, 0, 1, 0))
            {
                const auto it = t.conversionsByKey.find(app::ConversionKey(9, 0, 1, value));
                for (const wxl_db2::wdc5::Row* row : it->second)
                    namedByAValue = namedByAValue || t.conversion->Value(*row, "ChrCustomizationChoiceID") == c;
            }
            if (!namedByAValue && !unnamed) unnamed = c;
        }
        if (unnamed)
        {
            std::replace(ids.begin(), ids.end(), first[0].optionId == skin.optionId ? first[0].choiceId : 0u, unnamed);
            for (uint32_t& id : ids)
                if (WXL_ChrChoiceInfo c{}; app::ChoiceInfo(id, c) && c.optionId == skin.optionId) id = unnamed;
            Check(app::LegacyBytesForChoices(9, 0, 1, ids.data(), static_cast<uint32_t>(ids.size()), look) && look.exact[0] == WXL_LEGACY_NEAREST,
                  "a skin no value names: the nearest value, told as such");
            std::printf("goblin skin %u (%s), named by no value of the skin byte: the nearest value is %u\n", unnamed,
                        Name(app::ChoiceName(unnamed)), look.bytes[0]);
        }
        Check(!app::LegacyBytesForChoices(250, 0, 1, ids.data(), 1, look), "no bytes for a race of no ChrModel");
    }
}
