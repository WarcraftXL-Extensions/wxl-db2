// SPDX-License-Identifier: GPL-3.0-or-later
// Who may take a choice (wxl.appearance) on real tables: WXL_DB2_APPEARANCE_DIR names a folder holding
// DBFilesClient\ with the character tables (a deployment's db patch); skipped without.
//
// The rule on goblins (race 9) choice by choice, then on every race, sex and class of the set: a completed look is one
// the rule accepts, a filtered list too, the choices an option offers are those the list accepts in their place, the
// five bytes read backwards give the choices back, and LegacyValues answers as it did before the rule was one.
//
// WXL_DB2_RULES_OUT: a file the verdicts are written to (tests/RulesDump.hpp), to compare with a server's validation
// of the same tables. WXL_DB2_RULES_DOMAIN and WXL_DB2_RULES_MEASURE: a file of appearance bytes and a file for the
// count of the looks ResolveChoices gives from them that the rule refuses. A line of the first is "race sex class |
// skin:face ... | style:colour ... | facial ..." (the pairs and values a client offers), "race sex class legacy" for
// every value LegacyValues gives each byte, "race sex class each" for every value the conversion names, one byte at a
// time, or "race sex class none" for a look of no bytes.

#include "Check.hpp"
#include "RulesDump.hpp"

#include "schemas/appearance/AppearanceStore.hpp"
#include "schemas/appearance/Rules.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    using test::Check;
    namespace app = wxl_db2::appearance;

    const std::vector<uint32_t> kRaces = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 32, 37};
    // The classes of the client, and the demon hunter (12): the classes a ClassMask of the retail tables names.
    const std::vector<uint32_t> kClasses = {1, 2, 3, 4, 5, 6, 7, 8, 9, 11};

    std::vector<WXL_RuledChoice> List(std::initializer_list<uint32_t> choices)
    {
        std::vector<WXL_RuledChoice> list;
        for (const uint32_t c : choices) list.push_back({0, c, {99, 99, 99, 99}});
        return list;
    }

    std::vector<WXL_RuledChoice> Complete(uint32_t race, uint32_t sex, uint32_t cls, const uint8_t* bytes,
                                          std::vector<WXL_RuledChoice>* given = nullptr)
    {
        WXL_RuledChoice out[64];
        const uint32_t n = app::CompleteChoices(race, sex, cls, bytes, given ? given->data() : nullptr,
                                                given ? static_cast<uint32_t>(given->size()) : 0, out, 64);
        return {out, out + std::min<uint32_t>(n, 64)};
    }

    std::vector<uint32_t> Offered(uint32_t race, uint32_t sex, uint32_t cls, uint32_t option, const std::vector<WXL_RuledChoice>* look)
    {
        uint32_t out[512];
        const uint32_t n = app::OfferedChoices(race, sex, cls, option, look ? look->data() : nullptr,
                                               look ? static_cast<uint32_t>(look->size()) : 0, out, 512);
        return {out, out + std::min<uint32_t>(n, 512)};
    }

    bool Has(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }

    bool HasChoice(const std::vector<WXL_RuledChoice>& list, uint32_t choice)
    {
        return std::any_of(list.begin(), list.end(), [&](const WXL_RuledChoice& e) { return e.choiceId == choice; });
    }

    std::vector<WXL_ChrOption> Options(uint32_t race, uint32_t sex)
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

    std::vector<uint32_t> ChoicesOf(uint32_t option)
    {
        std::vector<uint32_t> choices;
        for (uint32_t i = 0; i < app::ChoiceCount(option); ++i)
        {
            WXL_ChrChoice c{};
            if (app::ChoiceAt(option, i, c)) choices.push_back(c.id);
        }
        return choices;
    }

    const char* Name(const char* text) { return text && *text ? text : "?"; }

    /// LegacyValues by its own rule as it was written before the shared one, from the tables themselves: a value is open when each option its rows
    /// name has a choice of no requirement row, or of one with ReqType bit 0, the class in its ClassMask (0 and -1:
    /// every class; no class: a warrior) and neither achievement, quest nor item.
    std::vector<uint8_t> LegacyValuesOfVersion8(const app::AppearanceTables& t, uint32_t race, uint32_t sex, uint32_t cls, uint32_t byte)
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
                const wxl_db2::wdc5::Row* choice = t.choice.Find(t.conversion.Value(*row, "ChrCustomizationChoiceID"));
                if (!choice) continue;
                const uint32_t of = t.choice.Value(*choice, "ChrCustomizationOptionID");
                const wxl_db2::wdc5::Row* option = of ? t.option.Find(of) : nullptr;
                if (!option || t.option.Value(*option, "ChrModelID") != model) continue;
                const uint32_t reqId = t.choice.Value(*choice, "ChrCustomizationReqID");
                const wxl_db2::wdc5::Row* req = reqId ? t.req.Find(reqId) : nullptr;
                bool ok = true;
                if (req)
                {
                    const uint32_t classes = t.req.Value(*req, "ClassMask");
                    ok = (t.req.Value(*req, "ReqType") & 1) &&
                         (!classes || classes == 0xFFFFFFFFu || (classes & (1u << ((cls ? cls : 1) - 1)))) &&
                         !t.req.Value(*req, "ReqAchievementID") && !t.req.Value(*req, "ReqQuestID") &&
                         !t.req.Value(*req, "ReqItemModifiedAppearanceID");
                }
                open[of] = open[of] || ok;
            }
            if (open.empty() || std::any_of(open.begin(), open.end(), [](const auto& o) { return !o.second; })) continue;
            values.push_back(static_cast<uint8_t>(data));
        }
        return values;
    }

    std::vector<uint8_t> LegacyValues(uint32_t race, uint32_t sex, uint32_t cls, uint32_t byte)
    {
        uint8_t v[256];
        const uint32_t n = app::LegacyValues(race, sex, cls, byte, v, 256);
        return {v, v + std::min<uint32_t>(n, 256)};
    }

    /// This extension's rule as a source of verdicts (tests/RulesDump.hpp).
    rules_dump::Source OwnSource()
    {
        rules_dump::Source source;
        source.pairs = [](uint32_t race, uint32_t sex) {
            std::vector<rules_dump::Entry> pairs;
            for (const WXL_ChrOption& o : Options(race, sex))
                for (const uint32_t c : ChoicesOf(o.id)) pairs.push_back({o.id, c});
            return pairs;
        };
        const auto judged = [](uint32_t race, uint32_t sex, uint32_t cls, const std::vector<rules_dump::Entry>& list, uint32_t& refused) {
            std::vector<WXL_RuledChoice> ruled;
            for (const rules_dump::Entry& e : list) ruled.push_back({e.option, e.choice, {}});
            refused = app::JudgeChoices(race, sex, cls, ruled.data(), static_cast<uint32_t>(ruled.size()));
            return ruled;
        };
        source.judge = [judged](uint32_t race, uint32_t sex, uint32_t cls, const std::vector<rules_dump::Entry>& list, size_t& at) {
            uint32_t refused = 0;
            const std::vector<WXL_RuledChoice> ruled = judged(race, sex, cls, list, refused);
            for (size_t i = 0; i < ruled.size(); ++i)
                if (ruled[i].verdict.rule)
                {
                    at = i;
                    const WXL_RuleVerdict& v = ruled[i].verdict;
                    return rules_dump::Verdict{v.rule, v.ofOption, v.requirementId, v.neededOptionId};
                }
            return rules_dump::Verdict{};
        };
        source.accepts = [judged](uint32_t race, uint32_t sex, uint32_t cls, const std::vector<rules_dump::Entry>& list) {
            uint32_t refused = 0;
            judged(race, sex, cls, list, refused);
            return refused == 0;
        };
        return source;
    }

    /// The looks ResolveChoices gives from appearance bytes, held to the rule: how many hold a choice it refuses,
    /// which choices, and how many looks CompleteChoices would give otherwise from the same bytes.
    void Measure(const app::AppearanceTables& t, const char* domainFile, const char* outFile)
    {
        std::ifstream domain(domainFile);
        std::FILE* out = std::fopen(outFile, "w");
        if (!domain || !out)
        {
            std::printf("measure: cannot open %s or %s\n", domainFile, outFile);
            return;
        }
        struct Case
        {
            uint64_t looks = 0;
            std::string example;
        };
        using Pair = std::array<uint8_t, 2>;
        uint64_t allLooks = 0, allRefused = 0, allChanged = 0;
        std::string line;
        const auto start = std::chrono::steady_clock::now();
        while (std::getline(domain, line))
        {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream in(line);
            uint32_t race = 0, sex = 0, cls = 0;
            in >> race >> sex >> cls;
            std::vector<Pair> skinFace, styleColour;
            std::vector<uint8_t> facial;
            std::string token;
            int group = -1;
            bool legacy = false, each = false, noBytes = false;
            while (in >> token)
            {
                if (token == "legacy")
                    legacy = true;
                else if (token == "each")
                    each = true;
                else if (token == "none")
                    noBytes = true;
                else if (token == "|")
                    ++group;
                else if (const size_t colon = token.find(':'); colon != std::string::npos)
                {
                    const Pair pair{static_cast<uint8_t>(std::stoul(token.substr(0, colon))), static_cast<uint8_t>(std::stoul(token.substr(colon + 1)))};
                    (group == 0 ? skinFace : styleColour).push_back(pair);
                }
                else
                    facial.push_back(static_cast<uint8_t>(std::stoul(token)));
            }
            if (legacy)
            {
                // Every value of every byte, a byte of no value left 0.
                const auto valuesOf = [&](uint32_t byte) {
                    std::vector<uint8_t> v = LegacyValues(race, sex, cls, byte);
                    if (v.empty()) v.push_back(0);
                    return v;
                };
                for (const uint8_t skin : valuesOf(0))
                    for (const uint8_t face : valuesOf(1)) skinFace.push_back({skin, face});
                for (const uint8_t style : valuesOf(2))
                    for (const uint8_t colour : valuesOf(3)) styleColour.push_back({style, colour});
                facial = valuesOf(4);
            }
            if (skinFace.empty()) skinFace.push_back({0, 0});
            if (styleColour.empty()) styleColour.push_back({0, 0});
            if (facial.empty()) facial.push_back(0);
            std::vector<std::array<uint8_t, 5>> bytesOf;
            if (each)
            {
                // Every value the conversion names for a byte, the other bytes 0.
                for (uint32_t byte = 0; byte < 5; ++byte)
                    for (uint32_t value = 0; value < 256; ++value)
                        if (t.conversionsByKey.count(app::ConversionKey(race, sex, byte + 1, value)))
                        {
                            std::array<uint8_t, 5> one{};
                            one[byte] = static_cast<uint8_t>(value);
                            bytesOf.push_back(one);
                        }
            }
            else if (noBytes)
                bytesOf.push_back({});
            else
                for (const Pair& sf : skinFace)
                    for (const Pair& sc : styleColour)
                        for (const uint8_t hair : facial) bytesOf.push_back({sf[0], sf[1], sc[0], sc[1], hair});

            uint64_t looks = 0, refusedLooks = 0, changedLooks = 0;
            std::map<std::array<uint32_t, 5>, Case> cases;   // option, choice, rule, requirement, of the option -> looks
            std::map<std::array<uint32_t, 3>, Case> changes; // option, resolved choice, completed choice -> looks
            for (const std::array<uint8_t, 5>& look : bytesOf)
            {
                const uint8_t* b = noBytes ? nullptr : look.data();
                const auto bytesText = [&] {
                    char text[32];
                    std::snprintf(text, sizeof text, "%u,%u,%u,%u,%u", look[0], look[1], look[2], look[3], look[4]);
                    return noBytes ? std::string("none") : std::string(text);
                };
                uint32_t resolved[64];
                const uint32_t n = std::min<uint32_t>(app::ResolveChoices(race, sex, cls, b, nullptr, 0, resolved, 64), 64);
                WXL_RuledChoice list[64];
                for (uint32_t i = 0; i < n; ++i) list[i] = {0, resolved[i], {}};
                ++looks;
                if (app::JudgeChoices(race, sex, cls, list, n))
                {
                    ++refusedLooks;
                    for (uint32_t i = 0; i < n; ++i)
                        if (const WXL_RuledChoice& e = list[i]; e.verdict.rule)
                        {
                            Case& c = cases[{e.optionId, e.choiceId, e.verdict.rule, e.verdict.requirementId, e.verdict.ofOption}];
                            if (!c.looks++) c.example = bytesText();
                        }
                }
                WXL_RuledChoice completed[64];
                const uint32_t m = std::min<uint32_t>(app::CompleteChoices(race, sex, cls, b, nullptr, 0, completed, 64), 64);
                bool changed = false;
                for (uint32_t i = 0; i < n; ++i)
                {
                    uint32_t now = 0;
                    for (uint32_t k = 0; k < m; ++k)
                        if (completed[k].optionId == list[i].optionId) now = completed[k].choiceId;
                    if (now == list[i].choiceId) continue;
                    changed = true;
                    Case& c = changes[{list[i].optionId, list[i].choiceId, now}];
                    if (!c.looks++) c.example = bytesText();
                }
                for (uint32_t k = 0; k < m; ++k)
                {
                    bool had = false;
                    for (uint32_t i = 0; i < n; ++i) had = had || list[i].optionId == completed[k].optionId;
                    if (had) continue;
                    changed = true;
                    Case& c = changes[{completed[k].optionId, 0, completed[k].choiceId}];
                    if (!c.looks++) c.example = bytesText();
                }
                changedLooks += changed;
            }
            std::fprintf(out, "race %u sex %u class %u: %llu looks, %llu hold a choice the rule refuses, %llu differ once completed by the rule\n",
                         race, sex, cls, static_cast<unsigned long long>(looks), static_cast<unsigned long long>(refusedLooks),
                         static_cast<unsigned long long>(changedLooks));
            for (const auto& [key, c] : cases)
                std::fprintf(out, "  refused: option %u (%s) choice %u (%s) rule %u requirement %u%s: %llu looks, e.g. bytes %s\n", key[0],
                             Name(app::OptionName(key[0])), key[1], Name(app::ChoiceName(key[1])), key[2], key[3], key[4] ? " (the option's)" : "",
                             static_cast<unsigned long long>(c.looks), c.example.c_str());
            for (const auto& [key, c] : changes)
                std::fprintf(out, "  differs: option %u (%s) choice %u (%s) -> %u (%s): %llu looks, e.g. bytes %s\n", key[0],
                             Name(app::OptionName(key[0])), key[1], Name(app::ChoiceName(key[1])), key[2], Name(app::ChoiceName(key[2])),
                             static_cast<unsigned long long>(c.looks), c.example.c_str());
            std::fflush(out);
            allLooks += looks, allRefused += refusedLooks, allChanged += changedLooks;
        }
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::fprintf(out, "total: %llu looks, %llu hold a choice the rule refuses, %llu differ once completed by the rule (%.1f s)\n",
                     static_cast<unsigned long long>(allLooks), static_cast<unsigned long long>(allRefused),
                     static_cast<unsigned long long>(allChanged), seconds);
        std::fclose(out);
        std::printf("measure: %llu looks, %llu refused, %llu changed, %.1f s\n", static_cast<unsigned long long>(allLooks),
                    static_cast<unsigned long long>(allRefused), static_cast<unsigned long long>(allChanged), seconds);
    }
}

int main()
{
    const char* dir = std::getenv("WXL_DB2_APPEARANCE_DIR");
    if (!dir || !*dir)
    {
        std::printf("no WXL_DB2_APPEARANCE_DIR: skipped\n");
        return 77;
    }
    // The files named by the other variables are opened once the tables' folder is the current one.
    const auto absolute = [](const char* name) {
        const char* value = std::getenv(name);
        return value && *value ? std::filesystem::absolute(value).string() : std::string();
    };
    const std::string dumpFile = absolute("WXL_DB2_RULES_OUT"), domainFile = absolute("WXL_DB2_RULES_DOMAIN"),
                      measureFile = absolute("WXL_DB2_RULES_MEASURE");
    std::filesystem::current_path(dir);
    Check(app::Status().loaded, "the appearance tables load");
    if (!app::Status().loaded)
    {
        std::printf("  %s\n", app::Status().error.c_str());
        return test::Result();
    }
    const app::AppearanceTables& t = *app::LoadedTables();
    // A measure is run alone: the checks below are another run's.
    if (!domainFile.empty() && !measureFile.empty())
    {
        Measure(t, domainFile.c_str(), measureFile.c_str());
        return test::Result();
    }
    Check(app::Status().reqs > 0 && app::Status().reqChoices > 0 && app::Status().conversions > 0,
          "the requirement and conversion tables load");
    std::printf("races read for their bit: %u\n", app::Status().races);

    // ---- Goblin man (ChrModel 17): the rule, choice by choice.
    WXL_RuleVerdict v{};
    WXL_ChrChoiceInfo info{};
    Check(app::ChoiceInfo(1488, info) && app::ChoiceInfo(9158, info), "the goblin's ears and earrings are in the set");
    WXL_ChrChoiceInfo ears{}, studs{}, face{}, dkFace{}, dkEyes{};
    app::ChoiceInfo(1488, ears), app::ChoiceInfo(9158, studs), app::ChoiceInfo(1446, face), app::ChoiceInfo(1451, dkFace),
        app::ChoiceInfo(5676, dkEyes);
    const uint32_t earsOption = ears.optionId, earringsOption = studs.optionId;
    WXL_ChrOptionInfo earsInfo{};
    Check(app::OptionInfo(earsOption, earsInfo) && earsInfo.chrModelId == 17 && earsInfo.categoryId != 0 && earsInfo.requirementId == 0,
          "an option's columns: its ChrModel, its category, no requirement");
    Check(!app::OptionInfo(0x00FFFFFF, earsInfo) && !app::ChoiceInfo(0x00FFFFFF, info), "no columns for an unknown row");

    Check(app::RuleForOption(9, 0, 1, earsOption, &v) == WXL_RULE_ACCEPTED && v.rule == 0, "a goblin's ears are an open option");
    Check(app::RuleForOption(9, 1, 1, earsOption, &v) == WXL_RULE_NOT_AN_OPTION && v.ofOption, "not an option of a goblin woman");
    Check(app::RuleForOption(250, 0, 1, earsOption, &v) == WXL_RULE_NO_MODEL, "nor of a race of no ChrModel");
    // "Eye Style": an option whose own requirement is not offered to players (ReqType 2).
    uint32_t eyeStyle = 0;
    for (const WXL_ChrOption& o : Options(9, 0))
        if (app::RuleForOption(9, 0, 1, o.id, &v) == WXL_RULE_NOT_FOR_PLAYERS) eyeStyle = o.id;
    Check(eyeStyle && app::RuleForOption(9, 0, 1, eyeStyle, &v) == WXL_RULE_NOT_FOR_PLAYERS && v.ofOption && v.requirementId,
          "an option of a requirement without the player bit is closed, its requirement told");
    Check(Offered(9, 0, 1, eyeStyle, nullptr).empty() && !ChoicesOf(eyeStyle).empty(), "and offers none of its choices");
    Check(app::RuleForChoice(9, 0, 1, eyeStyle, ChoicesOf(eyeStyle)[0], nullptr, 0, &v) == WXL_RULE_NOT_FOR_PLAYERS && v.ofOption,
          "a choice of a closed option is refused by the option");

    Check(app::RuleForChoice(9, 0, 1, 0, 1446, nullptr, 0, &v) == WXL_RULE_ACCEPTED, "a face of every class but death knights: a warrior's");
    Check(app::RuleForChoice(9, 0, 6, 0, 1446, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS && !v.ofOption && v.requirementId == face.requirementId,
          "not a death knight's, its requirement told");
    Check(app::RuleForChoice(9, 0, 6, 0, 1451, nullptr, 0, &v) == WXL_RULE_ACCEPTED && app::RuleForChoice(9, 0, 1, 0, 1451, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS,
          "a death knight's face is no warrior's");
    Check(app::RuleForChoice(9, 0, 0, 0, 1446, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS, "no class: a requirement naming classes refuses");
    // the classless class (settings CustomizationClasslessClass, CustomizationClasslessStandIn)
    // - none: class 16 held to its own bit, which no requirement but "every class" holds: no goblin face at all
    Check(app::RuleForChoice(9, 0, 16, 0, 1446, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS && Offered(9, 0, 16, face.optionId, nullptr).empty(),
          "class 16 held to its bit: not even the face every class but death knights may take");
    // - the warrior's stand-in (the default): the same choices as a warrior, option by option, every race and sex of the set
    app::SetClasslessClass(16, 1);
    Check(app::RuleForChoice(9, 0, 16, 0, 1446, nullptr, 0, &v) == WXL_RULE_ACCEPTED && app::RuleForChoice(9, 0, 16, 0, 1451, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS,
          "the warrior's stand-in: a warrior's face, not a death knight's");
    {
        size_t options = 0, same = 0;
        for (const uint32_t race : { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 32u, 37u })
            for (const uint32_t sex : { 0u, 1u })
                for (const WXL_ChrOption& o : Options(race, sex))
                {
                    ++options;
                    if (Offered(race, sex, 16, o.id, nullptr) == Offered(race, sex, 1, o.id, nullptr)) ++same;
                }
        std::printf("the warrior's stand-in: %zu of %zu option(s) offer class 16 what they offer a warrior\n", same, options);
        Check(options > 0 && same == options, "the warrior's stand-in: every option offers class 16 a warrior's choices");
    }
    Check(app::RuleForChoice(9, 0, 17, 0, 1446, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS, "another class past the ids is still held to its bit");
    // - every class's (stand-in 0): the death knights' and demon hunters' own too, the requirement's other conditions applying
    app::SetClasslessClass(16, 0);
    Check(app::RuleForChoice(9, 0, 16, 0, 1446, nullptr, 0, &v) == WXL_RULE_ACCEPTED && app::RuleForChoice(9, 0, 16, 0, 1451, nullptr, 0, &v) == WXL_RULE_ACCEPTED,
          "every class's: a face of every class but death knights, and the death knights' own");
    Check(app::RuleForOption(9, 0, 16, eyeStyle, &v) == WXL_RULE_NOT_FOR_PLAYERS, "every class's: a requirement's other conditions still apply");
    Check(Offered(9, 0, 16, face.optionId, nullptr).size() > Offered(9, 0, 1, face.optionId, nullptr).size()
              && Offered(9, 0, 16, face.optionId, nullptr).size() > Offered(9, 0, 6, face.optionId, nullptr).size(),
          "every class's: more faces than a warrior and than a death knight");
    app::SetClasslessClass(0, 0);
    Check(app::RuleForChoice(9, 0, 16, 0, 1446, nullptr, 0, &v) == WXL_RULE_OTHER_CLASS, "settings back to 0: class 16 held to its bit");
    Check(app::RuleForChoice(9, 0, 1, earsOption, 9158, nullptr, 0, &v) == WXL_RULE_NOT_A_CHOICE, "a choice given with another option is none of it");
    Check(app::RuleForChoice(9, 0, 1, 0, 0x00FFFFFF, nullptr, 0, &v) == WXL_RULE_NOT_A_CHOICE, "nor an unknown choice");
    Check(app::RuleForChoice(9, 1, 1, 0, 1488, nullptr, 0, &v) == WXL_RULE_NOT_AN_OPTION, "a goblin man's ears are no goblin woman's");

    // Earrings "Studs" (9158) need the ears 'Sharp' (1488).
    auto round = List({1489}), sharp = List({1488}), none = List({1}); // `none`: a look of no entry (its count 0)
    Check(app::RuleForChoice(9, 0, 1, 0, 9158, nullptr, 0, &v) == WXL_RULE_ACCEPTED, "alone, a choice is not asked the choices it needs");
    Check(app::RuleForChoice(9, 0, 1, 0, 9158, round.data(), 1, &v) == WXL_RULE_NEEDS_CHOICE && v.neededOptionId == earsOption &&
              v.requirementId == studs.requirementId,
          "earrings that need other ears: refused, the option they need told");
    Check(app::RuleForChoice(9, 0, 1, 0, 9158, sharp.data(), 1, &v) == WXL_RULE_ACCEPTED, "accepted with the ears they need");
    Check(app::RuleForChoice(9, 0, 1, 0, 9158, none.data(), 0, &v) == WXL_RULE_NEEDS_CHOICE, "refused in an empty look");
    Check(!Has(Offered(9, 0, 1, earringsOption, &round), 9158) && Has(Offered(9, 0, 1, earringsOption, &sharp), 9158) &&
              Has(Offered(9, 0, 1, earringsOption, nullptr), 9158),
          "an option offers the choices its look carries");
    {
        // The look's own entry of the option is not read: the choice is judged in its place.
        auto look = List({1488, 9153});
        Check(app::RuleForChoice(9, 0, 1, 0, 9158, look.data(), 2, &v) == WXL_RULE_ACCEPTED &&
                  app::RuleForChoice(9, 0, 1, 0, 1489, look.data(), 2, &v) == WXL_RULE_ACCEPTED,
              "a choice is judged in the place of its option's entry");
    }

    // A list: the server's validation entry by entry, then what is left once the refused entries are out.
    {
        auto list = List({1489, 9158, 1426});
        Check(app::JudgeChoices(9, 0, 1, list.data(), 3) == 1 && list[0].verdict.rule == 0 && list[1].verdict.rule == WXL_RULE_NEEDS_CHOICE &&
                  list[2].verdict.rule == 0 && list[0].optionId == earsOption,
              "a list judged: one entry refused, the options written back");
        Check(app::FilterChoices(9, 0, 1, list.data(), 3) == 2 && list[1].verdict.rule == WXL_RULE_NEEDS_CHOICE, "filtered: two kept");
        auto empty = List({});
        Check(app::JudgeChoices(9, 0, 1, empty.data(), 0) == 0 && app::JudgeChoices(9, 0, 1, nullptr, 3) == 0, "an empty list is accepted");

        // Ears named twice: the earlier is the duplicate. Judged, the earrings find their ears among all the entries
        // (the server refuses the list for the duplicate); filtered, the ears left do not carry them.
        auto twice = List({1488, 1489, 9158});
        Check(app::JudgeChoices(9, 0, 1, twice.data(), 3) == 1 && twice[0].verdict.rule == WXL_RULE_DUPLICATE_OPTION && twice[2].verdict.rule == 0,
              "an option named twice: the earlier entry refused");
        Check(app::FilterChoices(9, 0, 1, twice.data(), 3) == 1 && twice[0].verdict.rule == WXL_RULE_DUPLICATE_OPTION &&
                  twice[1].verdict.rule == 0 && twice[2].verdict.rule == WXL_RULE_NEEDS_CHOICE,
              "filtered: the entry that needed the one taken out goes too");
        auto mixed = List({1451, 0x00FFFFFF, 1426});
        mixed.push_back({earsOption, 9158, {}});
        Check(app::FilterChoices(9, 0, 1, mixed.data(), 4) == 1 && mixed[0].verdict.rule == WXL_RULE_OTHER_CLASS &&
                  mixed[1].verdict.rule == WXL_RULE_NOT_A_CHOICE && mixed[2].verdict.rule == 0 && mixed[3].verdict.rule == WXL_RULE_NOT_A_CHOICE,
              "filtered: another class's, an unknown choice, a wrong option, each with its rule");
        auto lost = List({1488});
        Check(app::JudgeChoices(250, 0, 1, lost.data(), 1) == 1 && lost[0].verdict.rule == WXL_RULE_NO_MODEL, "no ChrModel: every entry refused");
    }

    // A whole look: a new character's first, a death knight's, and a look put right after a click.
    {
        const std::vector<WXL_RuledChoice> first = Complete(9, 0, 1, nullptr);
        Check(first.size() == 12 && HasChoice(first, 1456) && HasChoice(first, 9153), "a new goblin: a choice for each of its 12 open options");
        const std::vector<WXL_RuledChoice> dk = Complete(9, 0, 6, nullptr);
        Check(HasChoice(dk, 5676) && HasChoice(dk, 1451) && !HasChoice(dk, 1446), "a death knight: its eyes and a face of its class");
        const uint8_t zero[5] = {};
        const std::vector<WXL_RuledChoice> bytes = Complete(9, 0, 1, zero);
        Check(HasChoice(bytes, 1426) && HasChoice(bytes, 1488), "the bytes' choices where they may stand");
        auto click = List({1489, 9158});
        const std::vector<WXL_RuledChoice> after = Complete(9, 0, 1, zero, &click);
        Check(click[0].verdict.rule == 0 && click[1].verdict.rule == WXL_RULE_NEEDS_CHOICE && HasChoice(after, 1489) && HasChoice(after, 9153) &&
                  !HasChoice(after, 9158) && after.size() == bytes.size(),
              "after a click on other ears: the earrings they do not carry put back to the option's first offered");
        auto keep = List({1488, 9158});
        Check(HasChoice(Complete(9, 0, 1, zero, &keep), 9158) && keep[1].verdict.rule == 0, "kept with the ears they need");
        auto closed = List({1451});
        const std::vector<WXL_RuledChoice> other = Complete(9, 0, 1, nullptr, &closed);
        Check(closed[0].verdict.rule == WXL_RULE_OTHER_CLASS && !HasChoice(other, 1451) && other.size() == 12,
              "a given choice of another class left out, its option at its first offered");
        Check(Complete(250, 0, 1, nullptr).empty(), "no look for a race of no ChrModel");
        Check(app::CompleteChoices(9, 0, 1, nullptr, nullptr, 0, nullptr, 0) == 12, "the count is of the whole look, whatever the room");
    }

    // ---- Every race, sex and class of the set.
    {
        uint32_t looks = 0, refusedLooks = 0, missing = 0, offeredWrong = 0, filteredWrong = 0, byteLooks = 0, byteRefused = 0;
        for (const uint32_t race : kRaces)
            for (uint32_t sex = 0; sex < 2; ++sex)
            {
                if (!app::ChrModelForRace(race, sex)) continue;
                const std::vector<WXL_ChrOption> options = Options(race, sex);
                for (uint32_t cls = 1; cls <= 12; ++cls)
                {
                    std::vector<WXL_RuledChoice> look = Complete(race, sex, cls, nullptr);
                    ++looks;
                    refusedLooks += app::JudgeChoices(race, sex, cls, look.data(), static_cast<uint32_t>(look.size())) != 0;
                    for (const WXL_ChrOption& o : options)
                    {
                        const bool inLook = std::any_of(look.begin(), look.end(), [&](const WXL_RuledChoice& e) { return e.optionId == o.id; });
                        const std::vector<uint32_t> offered = Offered(race, sex, cls, o.id, &look);
                        // An option without an entry has nothing to offer in that look.
                        missing += !inLook && !offered.empty();
                        // The choices offered are those the list accepts in the place of the option's entry.
                        for (const uint32_t c : ChoicesOf(o.id))
                        {
                            std::vector<WXL_RuledChoice> with;
                            for (const WXL_RuledChoice& e : look)
                                if (e.optionId != o.id) with.push_back(e);
                            with.push_back({o.id, c, {}});
                            app::JudgeChoices(race, sex, cls, with.data(), static_cast<uint32_t>(with.size()));
                            const bool accepted = with.back().verdict.rule == WXL_RULE_ACCEPTED;
                            offeredWrong += accepted != Has(offered, c);
                            WXL_RuleVerdict one{};
                            app::RuleForChoice(race, sex, cls, o.id, c, look.data(), static_cast<uint32_t>(look.size()), &one);
                            offeredWrong += one.rule != with.back().verdict.rule || one.requirementId != with.back().verdict.requirementId;
                        }
                    }
                    // Each value of each byte: the look completed from it is accepted; the look ResolveChoices gives,
                    // once filtered, too.
                    for (uint32_t byte = 0; byte < 5; ++byte)
                        for (const uint8_t value : LegacyValues(race, sex, cls, byte))
                        {
                            uint8_t bytes[5] = {};
                            bytes[byte] = value;
                            std::vector<WXL_RuledChoice> fromBytes = Complete(race, sex, cls, bytes);
                            ++byteLooks;
                            byteRefused += app::JudgeChoices(race, sex, cls, fromBytes.data(), static_cast<uint32_t>(fromBytes.size())) != 0;
                            uint32_t resolved[64];
                            const uint32_t n = std::min<uint32_t>(app::ResolveChoices(race, sex, cls, bytes, nullptr, 0, resolved, 64), 64);
                            std::vector<WXL_RuledChoice> list, kept;
                            for (uint32_t i = 0; i < n; ++i) list.push_back({0, resolved[i], {}});
                            app::FilterChoices(race, sex, cls, list.data(), n);
                            for (const WXL_RuledChoice& e : list)
                                if (!e.verdict.rule) kept.push_back(e);
                            filteredWrong += app::JudgeChoices(race, sex, cls, kept.data(), static_cast<uint32_t>(kept.size())) != 0;
                        }
                }
            }
        std::printf("every race, sex and class: %u first looks, %u refused; %u options left out that had a choice to offer; %u choices "
                    "offered or judged otherwise than the list; %u looks of one byte, %u refused, %u filtered lists refused\n",
                    looks, refusedLooks, missing, offeredWrong, byteLooks, byteRefused, filteredWrong);
        Check(looks > 0 && refusedLooks == 0, "a completed look is one the rule accepts, for every race, sex and class");
        Check(missing == 0, "and has a choice for every option that offers one in it");
        Check(offeredWrong == 0, "the choices an option offers are those the list accepts in their place");
        Check(byteLooks > 0 && byteRefused == 0, "a look completed from a value of a byte is accepted");
        Check(filteredWrong == 0, "what a filter leaves of a look is accepted");
    }

    // ---- LegacyValues as before the rule was one (its own rule, from the tables), every race, sex, class and byte.
    {
        uint32_t asked = 0, different = 0, values = 0;
        for (const uint32_t race : kRaces)
            for (uint32_t sex = 0; sex < 2; ++sex)
                for (uint32_t cls = 0; cls <= 12; ++cls)
                    for (uint32_t byte = 0; byte < 5; ++byte)
                    {
                        const std::vector<uint8_t> now = LegacyValues(race, sex, cls, byte), before = LegacyValuesOfVersion8(t, race, sex, cls, byte);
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
                    namedByAValue = namedByAValue || t.conversion.Value(*row, "ChrCustomizationChoiceID") == c;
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

    // ---- The counts a server's validation of the same tables gives (its classes: the client's ten; the demon hunter
    // apart). A choice is open to a class when it may stand alone, the choices it needs not asked.
    {
        uint32_t total = 0, everyClass = 0, someClasses = 0, demonHunter = 0, never = 0, needing = 0;
        std::map<std::array<uint32_t, 3>, uint32_t> neverBy; // requirement, rule, of the option -> choices
        const std::vector<WXL_RuledChoice> empty(1);
        for (const uint32_t race : kRaces)
            for (uint32_t sex = 0; sex < 2; ++sex)
                for (const WXL_ChrOption& o : Options(race, sex))
                    for (const uint32_t c : ChoicesOf(o.id))
                    {
                        ++total;
                        uint32_t open = 0, firstOpen = 0;
                        WXL_RuleVerdict refusal{};
                        for (const uint32_t cls : kClasses)
                        {
                            WXL_RuleVerdict alone{};
                            if (!app::RuleForChoice(race, sex, cls, o.id, c, nullptr, 0, &alone))
                            {
                                if (!open++) firstOpen = cls;
                            }
                            else
                                refusal = alone;
                        }
                        if (open == kClasses.size())
                            ++everyClass;
                        else if (open)
                            ++someClasses;
                        else if (!app::RuleForChoice(race, sex, 12, o.id, c, nullptr, 0, nullptr))
                            ++demonHunter;
                        else
                            ++never, ++neverBy[{refusal.requirementId, refusal.rule, refusal.ofOption}];
                        if (open && app::RuleForChoice(race, sex, firstOpen, o.id, c, empty.data(), 0, nullptr) == WXL_RULE_NEEDS_CHOICE) ++needing;
                    }
        std::printf("%u choices over the set's models: %u open to every class, %u locked to some classes, %u to the demon hunter alone, "
                    "%u never offered to players; %u need another choice\n",
                    total, everyClass, someClasses, demonHunter, never, needing);
        for (const auto& [key, count] : neverBy)
            std::printf("  never offered: %u choices by requirement %u, rule %u%s\n", count, key[0], key[1], key[2] ? " (the option's)" : "");
        Check(total > 0 && total == everyClass + someClasses + demonHunter + never, "every choice of the set's models counted");
    }

    if (!dumpFile.empty())
    {
        if (std::FILE* out = std::fopen(dumpFile.c_str(), "w"))
        {
            rules_dump::Dump(out, OwnSource(), kRaces, 12);
            std::fclose(out);
            std::printf("verdicts written to %s\n", dumpFile.c_str());
        }
        else
            Check(false, "the verdicts' file opens");
    }
    return test::Result();
}
