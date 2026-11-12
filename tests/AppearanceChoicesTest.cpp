// SPDX-License-Identifier: GPL-3.0-or-later
// A character's choices and geosets on real tables: WXL_DB2_APPEARANCE_DIR names a folder holding DBFilesClient\ with
// the character tables (a deployment's db patch); skipped without. Goblins (race 9): the client's appearance bytes
// through ChrCustomizationConversion, a death knight's eyes, earrings that need their ears, the first allowed choices
// of a display without them, and each recipe's governed geosets.

#include "Check.hpp"

#include "schemas/appearance/AppearanceStore.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
    using test::Check;
    namespace app = wxl_db2::appearance;

    std::vector<uint32_t> Resolve(uint32_t race, uint32_t sex, uint32_t cls, const uint8_t* bytes,
                                  std::vector<uint32_t> extra = {})
    {
        uint32_t out[64];
        const uint32_t n = app::ResolveChoices(race, sex, cls, bytes, extra.data(), static_cast<uint32_t>(extra.size()), out, 64);
        return {out, out + n};
    }

    bool Has(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }
    bool Has16(const std::vector<uint16_t>& v, uint16_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }

    void Print(const char* what, uint32_t race, uint32_t sex, const std::vector<uint32_t>& choices)
    {
        app::Recipe r;
        app::BuildForCharacter(race, sex, choices.data(), static_cast<uint32_t>(choices.size()), r);
        std::printf("%s: %zu choices:", what, choices.size());
        for (uint32_t c : choices)
            std::printf(" %u(%s)", c, app::ChoiceName(c) ? app::ChoiceName(c) : "?");
        std::printf("\n  shown:");
        for (uint16_t g : r.geosets)
            std::printf(" %u", g);
        std::printf("\n  governed: %zu\n", r.governed.size());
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
    std::filesystem::current_path(dir);
    Check(app::Status().loaded, "the appearance tables load");
    if (!app::Status().loaded)
        std::printf("  %s\n", app::Status().error.c_str());
    Check(app::Status().conversions > 0 && app::Status().reqs > 0 && app::Status().reqChoices > 0,
          "the conversion and requirement tables load");

    // goblin male: ChrModel 17; female 18 (ChrRaceXChrModel).
    Check(app::ChrModelForRace(9, 0) == 17 && app::ChrModelForRace(9, 1) == 18, "goblins are ChrModels 17 and 18");
    uint32_t race = 0, sex = 9;
    Check(app::ChrModelForCreatureModel(831, race, sex) == 17 && race == 9 && sex == 0, "CreatureModelData 831 is ChrModel 17");
    Check(app::ChrModelForCreatureModel(832, race, sex) == 18 && race == 9 && sex == 1, "CreatureModelData 832 is ChrModel 18");
    // The retail player displays (ChrModel.DisplayID): the human woman's 56658 (ChrModel 2), the dwarf man's 49242.
    Check(app::DisplayForChrModel(app::ChrModelForRace(1, 1)) == 56658, "the human woman's ChrModel is drawn with display 56658");
    Check(app::DisplayForChrModel(app::ChrModelForRace(3, 0)) == 49242, "the dwarf man's ChrModel is drawn with display 49242");
    Check(app::DisplayForChrModel(0) == 0, "no display for an unknown ChrModel");

    // No bytes: one choice per option, the first allowed: hair Topknot (1456), no earrings (9153), no nose ring (9166).
    const std::vector<uint32_t> none = Resolve(9, 0, 0, nullptr);
    Print("male, no bytes", 9, 0, none);
    // 13 options; Eye Style's choices are all of a requirement not offered at creation (ReqType 2): left without.
    Check(none.size() == 12, "a choice for each option offered at creation (12 of 13)");
    Check(Has(none, 1456) && Has(none, 9153) && Has(none, 9166), "the first allowed: Topknot, no earrings, no nose ring");

    // Bytes (skin 0, face 0, hair style 0, hair colour 0, facial hair 0): the conversion's choices.
    const uint8_t zero[5] = {0, 0, 0, 0, 0};
    const std::vector<uint32_t> fromBytes = Resolve(9, 0, 0, zero);
    Print("male, bytes 0", 9, 0, fromBytes);
    Check(Has(fromBytes, 1426), "skin byte 0 -> Skin Color 1426 (conversion 1376)");
    Check(Has(fromBytes, 1488), "facial hair byte 0 -> Ears 'Sharp' 1488");

    // A death knight: the Eye Color choice kept for class 6 (5676: geosets 1701 and 5100).
    const std::vector<uint32_t> dk = Resolve(9, 0, 6, zero);
    Print("male death knight", 9, 0, dk);
    Check(Has(dk, 5676), "a death knight takes the eyes kept for its class");
    // Its face: the converted one (1446) is of every class but death knights (ClassMask 32735): the first allowed, 1451.
    Check(Has(dk, 1451) && !Has(dk, 1446), "and a face its requirement allows it");
    app::Recipe r;
    app::BuildForCharacter(9, 0, dk.data(), static_cast<uint32_t>(dk.size()), r);
    Check(Has16(r.geosets, 1701) && Has16(r.governed, 1702) && Has16(r.governed, 5100), "its glow shown, the other eyes governed");

    // Earrings "Studs" (9158) need the ears 'Sharp' (1488); with 'Round' (1489) they are put back to none.
    const std::vector<uint32_t> studs = Resolve(9, 0, 0, zero, {1489, 9158});
    Check(Has(studs, 1489) && !Has(studs, 9158) && Has(studs, 9153), "earrings that need other ears put back to none");
    const std::vector<uint32_t> studsSharp = Resolve(9, 0, 0, zero, {1488, 9158});
    Check(Has(studsSharp, 9158), "earrings kept with the ears they need");

    // Governed: the hair style option governs every hair geoset; a style shows one.
    app::BuildForCharacter(9, 0, fromBytes.data(), static_cast<uint32_t>(fromBytes.size()), r);
    Check(Has16(r.governed, 2) && Has16(r.governed, 22) && Has16(r.governed, 4001) && Has16(r.governed, 3508),
          "hair, chin and earrings geosets governed");

    // A creature display of geoset data: gnoll2.m2's 122080, one geoset of each of its 13 groups.
    app::Recipe creature;
    if (app::BuildForCreature(122080, creature))
    {
        std::vector<uint16_t> g = creature.geosets;
        std::sort(g.begin(), g.end());
        const std::vector<uint16_t> want = {102, 202, 303, 401, 502, 605, 702, 802, 903, 1001, 1102, 1201, 1302};
        Check(g == want, "display 122080's geosets: group GeosetIndex + 1 at GeosetValue");
    }

    // An NPC's look (CreatureDisplayInfoOption, when the set holds it): extra 156939 names a goblin male's 13 choices,
    // kept as they are; then the deployed HD NPCs' extras, each checked only in a set of its race (a full retail one).
    if (app::Status().displayOptions > 0)
    {
        const struct { uint32_t extra, race, sex; } npcs[] = {
            {156939, 9, 0}, {157680, 1, 0}, {157681, 1, 1}, {157682, 8, 0}, {157683, 8, 1}, {157979, 2, 0}, {157980, 2, 1},
        };
        for (const auto& e : npcs)
        {
            if (!app::ChrModelForRace(e.race, e.sex))
                continue;
            uint32_t named[64], out[64], namedCount = 0;
            const uint32_t m = std::min<uint32_t>(app::ExtraChoices(e.extra, named, 64), 64);
            const uint32_t k = app::ResolveExtraChoices(e.extra, e.race, e.sex, 0, out, 64, &namedCount);
            const std::vector<uint32_t> look(out, out + k);
            char what[64];
            std::snprintf(what, sizeof what, "extra %u (race %u sex %u, %u named)", e.extra, e.race, e.sex, namedCount);
            Print(what, e.race, e.sex, look);
            if (e.extra == 156939) Check(m == 13 && namedCount == 13, "extra 156939 names 13 choices");
            Check(m > 0 && k >= m, "an NPC's extra row gives a choice per option it names, at least");
            Check(std::all_of(named, named + m, [&](uint32_t c) { return Has(look, c); }), "and every one kept as it is");
            app::Recipe rec;
            Check(app::BuildForCharacter(e.race, e.sex, look.data(), k, rec) && !rec.geosets.empty(), "its recipe builds");
        }
        uint32_t out[64], namedCount = 7;
        Check(app::ResolveExtraChoices(1, 9, 0, 0, out, 64, &namedCount) == 0 && namedCount == 0,
              "an extra row of no option names nothing (the bytes' way)");
    }

    for (uint32_t s = 0; s < 2; ++s)
    {
        const std::vector<uint32_t> c = Resolve(9, s, 0, nullptr);
        Print(s ? "female, no bytes" : "male, no bytes (again)", 9, s, c);
    }

    // What a look names beside its recipe (ExtrasForCharacter), when the set holds the races and the three tables
    // (ChrCustomizationBoneSet, ChrCustItemGeoModify, ChrCustomizationCondModel).
    {
        app::Extras extras;
        // A goblin: geosets and materials only, no bone set (the race has none).
        const std::vector<uint32_t> goblin = Resolve(9, 0, 0, nullptr);
        Check(app::ExtrasForCharacter(9, 0, goblin.data(), static_cast<uint32_t>(goblin.size()), extras), "a goblin's extras build");
        Check(extras.elements[WXL_ELEMENT_GEOSET] > 0 && extras.elements[WXL_ELEMENT_MATERIAL] > 0 &&
                  extras.elements[WXL_ELEMENT_BONE_SET] == 0 && extras.boneSets.empty() && !extras.condModelCreatureModelDataId,
              "a goblin names geosets and materials, no bone set, no model");
        Check(!app::ExtrasForCharacter(250, 0, goblin.data(), 1, extras), "no extras for a race of no ChrModel");

        if (app::Status().boneSets && app::ChrModelForRace(3, 0))
        {
            // A dwarf man of no bytes: his first face's bone set, a file of dwarfmale_hd.m2 (FileDataID 878772).
            const std::vector<uint32_t> dwarf = Resolve(3, 0, 0, nullptr);
            Check(app::ExtrasForCharacter(3, 0, dwarf.data(), static_cast<uint32_t>(dwarf.size()), extras), "a dwarf's extras build");
            std::printf("dwarf man, no bytes: %u bone set element(s), %zu named", extras.elements[WXL_ELEMENT_BONE_SET], extras.boneSets.size());
            for (const WXL_BoneSet& b : extras.boneSets)
                std::printf(" (file %u, model %u, choice %u)", b.boneFileDataId, b.modelFileDataId, b.choiceId);
            std::printf("\n");
            Check(extras.elements[WXL_ELEMENT_BONE_SET] == 1 && extras.boneSets.size() == 1 && extras.missingRows == 0,
                  "a dwarf's face names one bone set");
            Check(!extras.boneSets.empty() && extras.boneSets[0].modelFileDataId == 878772 && extras.boneSets[0].boneFileDataId &&
                      Has(dwarf, extras.boneSets[0].choiceId),
                  "of dwarfmale_hd.m2, by a choice of the look");
        }
        if (app::Status().boneSets && app::Status().condModels && app::ChrModelForRace(2, 0))
        {
            // An orc man: each face has a bone set for the hunched model and one for the upright one, by the Upright
            // option's choice (438 Hunched, 439 Upright: the conditional model, CreatureModelData 10882).
            std::vector<uint32_t> orc = Resolve(2, 0, 0, nullptr);
            Check(Has(orc, 438) && !Has(orc, 439), "an orc of no bytes is hunched");
            Check(app::ExtrasForCharacter(2, 0, orc.data(), static_cast<uint32_t>(orc.size()), extras), "an orc's extras build");
            Check(extras.boneSets.size() == 1 && extras.boneSets[0].modelFileDataId == 917116 && !extras.condModelCreatureModelDataId,
                  "hunched: one bone set, of orcmale_hd.m2, no other model");
            const uint32_t hunchedFile = extras.boneSets.empty() ? 0 : extras.boneSets[0].boneFileDataId;
            std::replace(orc.begin(), orc.end(), 438u, 439u);
            Check(app::ExtrasForCharacter(2, 0, orc.data(), static_cast<uint32_t>(orc.size()), extras), "an upright orc's extras build");
            Check(extras.boneSets.size() == 1 && extras.boneSets[0].modelFileDataId == 1968587 &&
                      extras.boneSets[0].boneFileDataId != hunchedFile,
                  "upright: the same face's other bone set, of orcmaleupright.m2");
            Check(extras.elements[WXL_ELEMENT_COND_MODEL] == 1 && extras.condModelCreatureModelDataId == 10882,
                  "upright: the conditional model 10882");
            std::printf("upright orc: model data %u, file %u\n", extras.condModelCreatureModelDataId, extras.condModelFileDataId);
        }
        if (app::Status().itemGeoModifies && app::ChrModelForRace(5, 0))
        {
            // An undead man: Skin Type Bony (6527, the first) changes no item geoset; Mottled (6528) changes the
            // cloak's (group 15) values 2 to 10 into 11 to 19.
            std::vector<uint32_t> undead = Resolve(5, 0, 0, nullptr);
            Check(Has(undead, 6527), "an undead of no bytes is bony");
            Check(app::ExtrasForCharacter(5, 0, undead.data(), static_cast<uint32_t>(undead.size()), extras) &&
                      extras.itemGeoModifies.empty(),
                  "bony: no item geoset change");
            std::replace(undead.begin(), undead.end(), 6527u, 6528u);
            Check(app::ExtrasForCharacter(5, 0, undead.data(), static_cast<uint32_t>(undead.size()), extras) &&
                      extras.itemGeoModifies.size() == 9 && extras.elements[WXL_ELEMENT_ITEM_GEO_MODIFY] == 9,
                  "mottled: nine item geoset changes");
            bool cloak = !extras.itemGeoModifies.empty();
            for (const WXL_ItemGeoModify& change : extras.itemGeoModifies)
                cloak = cloak && change.geosetType == 15 && change.replacement == change.original + 9;
            Check(cloak, "each the cloak's value n shown as n + 9");
        }
    }
    return test::Result();
}
