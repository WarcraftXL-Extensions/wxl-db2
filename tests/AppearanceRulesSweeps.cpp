// SPDX-License-Identifier: GPL-3.0-or-later
// The rule over every race, sex and class of the set: completed looks, offered choices, and the counts by class.

#include "AppearanceRulesHelpers.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <vector>

namespace rules_test
{
    // ---- Every race, sex and class of the set.
    void CheckEverySet()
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

    // ---- The counts a server's validation of the same tables gives (its classes: the client's ten; the demon hunter
    // apart). A choice is open to a class when it may stand alone, the choices it needs not asked.
    void CheckClassCounts()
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
}
