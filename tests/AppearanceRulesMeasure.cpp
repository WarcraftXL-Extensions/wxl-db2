// SPDX-License-Identifier: GPL-3.0-or-later
// The looks ResolveChoices gives from a file of appearance bytes, held to the rule and counted (WXL_DB2_RULES_MEASURE).

#include "AppearanceRulesHelpers.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace rules_test
{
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
