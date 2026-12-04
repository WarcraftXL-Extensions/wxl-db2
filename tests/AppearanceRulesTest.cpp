// SPDX-License-Identifier: GPL-3.0-or-later
// Who may take a choice (wxl.appearance) on real tables: WXL_DB2_APPEARANCE_DIR names a folder holding
// DBFilesClient\ with the character tables (a deployment's db patch), or that DBFilesClient folder itself; skipped
// without.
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

#include "AppearanceRoot.hpp"
#include "AppearanceRulesHelpers.hpp"
#include "Check.hpp"
#include "RulesDump.hpp"

#include "schemas/appearance/AppearanceStore.hpp"
#include "schemas/appearance/Rules.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
    using namespace rules_test;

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
    const std::filesystem::path root = test::AppearanceRoot(dir);
    if (root.empty())
    {
        std::printf("skipped: WXL_DB2_APPEARANCE_DIR holds no DBFilesClient\\ with chrcustomizationchoice.db2\n");
        return 77;
    }
    std::filesystem::current_path(root);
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

    CheckEverySet();
    CheckLegacyValues(t);
    CheckBytesBackwards(t);
    CheckClassCounts();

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
