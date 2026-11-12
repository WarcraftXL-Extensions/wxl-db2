// SPDX-License-Identifier: GPL-3.0-or-later
// The verdicts of "who may take a choice" on a set of tables, as text: two implementations of the rule (this
// extension's and a server's validation, each wrapped as a Source) write the same file when they agree. Nothing
// here knows either implementation: the lists are made from the tables' ids alone, by a fixed generator.

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <vector>

namespace rules_dump
{
    struct Entry
    {
        uint32_t option = 0, choice = 0;
    };

    /// Why a list is refused: the rule (0: accepted; the numbers of WXL_RULE_*), whether it is the option's own,
    /// the requirement that refuses and the option a needed choice is missing of.
    struct Verdict
    {
        uint32_t rule = 0, ofOption = 0, requirement = 0, neededOption = 0;
    };

    struct Source
    {
        /// Every (option, choice) of a race and sex, in any order; empty for a pair of no model.
        std::function<std::vector<Entry>(uint32_t race, uint32_t sex)> pairs;
        /// A list of distinct options sorted by option: the verdict of the first entry refused in that order
        /// (`refused` its index), or accepted.
        std::function<Verdict(uint32_t race, uint32_t sex, uint32_t cls, const std::vector<Entry>& list, size_t& refused)> judge;
        /// Any list, options named twice too: accepted or not.
        std::function<bool(uint32_t race, uint32_t sex, uint32_t cls, const std::vector<Entry>& list)> accepts;
    };

    inline void SortByOption(std::vector<Entry>& list)
    {
        std::stable_sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return a.option < b.option; });
    }

    inline void PrintList(std::FILE* out, const std::vector<Entry>& list)
    {
        for (const Entry& e : list) std::fprintf(out, " %u=%u", e.option, e.choice);
    }

    /// Writes, for each race, sex and class (0 to `lastClass`):
    ///  S: each choice alone in a list, its verdict;
    ///  B: a base list, the first accepted choice of each option in id order (accepted by construction);
    ///  M: the base list with one entry replaced by another choice of its option, or one entry taken out: its verdict
    ///     and the entry refused;
    ///  F: the base list with one entry given a choice of another option, or with an entry of another race and sex
    ///     added: its verdict and the entry refused;
    ///  R: lists drawn at random among all the pairs, options named twice too: accepted or not.
    inline void Dump(std::FILE* out, const Source& source, const std::vector<uint32_t>& races, uint32_t lastClass)
    {
        for (const uint32_t race : races)
            for (uint32_t sex = 0; sex < 2; ++sex)
            {
                std::vector<Entry> pairs = source.pairs(race, sex);
                std::sort(pairs.begin(), pairs.end(),
                          [](const Entry& a, const Entry& b) { return a.option != b.option ? a.option < b.option : a.choice < b.choice; });
                if (pairs.empty()) continue;
                // The pairs of another race and sex: no option of this one.
                const size_t self = static_cast<size_t>(std::find(races.begin(), races.end(), race) - races.begin());
                std::vector<Entry> foreign = source.pairs(races[(self + 1) % races.size()], 1 - sex);
                std::sort(foreign.begin(), foreign.end(),
                          [](const Entry& a, const Entry& b) { return a.option != b.option ? a.option < b.option : a.choice < b.choice; });
                for (uint32_t cls = 0; cls <= lastClass; ++cls)
                {
                    uint32_t seed = race * 1000003u + sex * 10007u + cls * 101u + 1u;
                    const auto next = [&seed] {
                        seed = seed * 1664525u + 1013904223u;
                        return seed >> 8;
                    };
                    size_t refused = 0;
                    for (const Entry& e : pairs)
                    {
                        const Verdict v = source.judge(race, sex, cls, {e}, refused);
                        std::fprintf(out, "S %u %u %u %u %u : %u %u %u %u\n", race, sex, cls, e.option, e.choice, v.rule, v.ofOption,
                                     v.requirement, v.neededOption);
                    }
                    // The base list: twice over the options, so a choice that needs a later option's gets its turn.
                    std::vector<Entry> base;
                    for (int pass = 0; pass < 2; ++pass)
                        for (const Entry& e : pairs)
                        {
                            if (std::any_of(base.begin(), base.end(), [&](const Entry& b) { return b.option == e.option; })) continue;
                            std::vector<Entry> with = base;
                            with.push_back(e);
                            SortByOption(with);
                            if (source.judge(race, sex, cls, with, refused).rule == 0) base = with;
                        }
                    std::fprintf(out, "B %u %u %u :", race, sex, cls);
                    PrintList(out, base);
                    std::fprintf(out, "\n");

                    for (int k = 0; k < 48 && !base.empty(); ++k)
                    {
                        std::vector<Entry> list = base;
                        const size_t at = next() % list.size();
                        if (k % 4 == 3)
                            list.erase(list.begin() + static_cast<std::ptrdiff_t>(at));
                        else
                        {
                            std::vector<uint32_t> others;
                            for (const Entry& e : pairs)
                                if (e.option == list[at].option) others.push_back(e.choice);
                            list[at].choice = others[next() % others.size()];
                        }
                        const Verdict v = source.judge(race, sex, cls, list, refused);
                        std::fprintf(out, "M %u %u %u %d : %u %u %u %u @%u |", race, sex, cls, k, v.rule, v.ofOption, v.requirement,
                                     v.neededOption, v.rule ? list[refused].option : 0u);
                        PrintList(out, list);
                        std::fprintf(out, "\n");
                    }
                    for (int k = 0; k < 8 && !base.empty(); ++k)
                    {
                        std::vector<Entry> list = base;
                        if (k % 2 == 0)
                        {
                            const size_t at = next() % list.size();
                            const Entry other = pairs[next() % pairs.size()];
                            if (other.option == list[at].option) continue;
                            list[at].choice = other.choice;
                        }
                        else
                        {
                            if (foreign.empty()) continue;
                            list.push_back(foreign[next() % foreign.size()]);
                            SortByOption(list);
                        }
                        const Verdict v = source.judge(race, sex, cls, list, refused);
                        std::fprintf(out, "F %u %u %u %d : %u %u %u %u @%u |", race, sex, cls, k, v.rule, v.ofOption, v.requirement,
                                     v.neededOption, v.rule ? list[refused].option : 0u);
                        PrintList(out, list);
                        std::fprintf(out, "\n");
                    }
                    for (int k = 0; k < 16; ++k)
                    {
                        std::vector<Entry> list;
                        const size_t n = 1 + next() % 6;
                        for (size_t i = 0; i < n; ++i) list.push_back(pairs[next() % pairs.size()]);
                        // One in four: a base list with one of its entries named again.
                        if (k % 4 == 0 && !base.empty())
                        {
                            list = base;
                            list.push_back(base[next() % base.size()]);
                        }
                        SortByOption(list);
                        std::fprintf(out, "R %u %u %u %d : %d |", race, sex, cls, k, source.accepts(race, sex, cls, list) ? 1 : 0);
                        PrintList(out, list);
                        std::fprintf(out, "\n");
                    }
                }
            }
    }
}
