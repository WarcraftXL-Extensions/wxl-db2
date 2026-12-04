// SPDX-License-Identifier: GPL-3.0-or-later
// What Build makes of the retail visuals the client would draw wrong, on real 12.1.7 files:
//  - kit animations: an animation by AnimKit takes the kit's first segment (Fireball 182402: precast 51, cast 53, the
//    client's own Fireball animations), an id past the client's AnimationData its retail fallback;
//  - attaches: an origin attach a positioner places on an attachment of the unit goes on it (Blizzard 64981: the cast
//    hands, positioners 24 -> 22 and 23 -> 21; Shadow Bolt 77979: positioner 251 -> 38), the virtual attachment 56 on
//    38 (Fireball's cast);
//  - moments: Blizzard's precast kit is its channel kit, its persistent area kit draws its area model (world effect)
//    and takes the effects of the second area kit;
//  - each fix off: the rows without them.
//
// WXL_DB2_MISSILE_RETAIL: the 12.1.7 reference DBFilesClient folder (flat). Skipped (77) without it.

#include "schemas/spellvisual/SpellVisuals.hpp"

#include "Check.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using namespace wxl_db2::client;
    using spellvisual::RetailTables;
    using test::Check;
    namespace fs = std::filesystem;

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::vector<uint8_t> FileIn(const char* dir, const std::string& name)
    {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(dir, ec))
            if (Lower(e.path().filename().string()) == name)
            {
                std::ifstream in(e.path(), std::ios::binary);
                return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            }
        return {};
    }

    bool ModelName(uint32_t id, char* out, uint32_t size)
    {
        std::snprintf(out, size, "fdid\\%u.m2", id);
        return false;
    }

    const SpellVisualRec* Visual(const spellvisual::Built& b, int32_t id)
    {
        for (const SpellVisualRec& v : b.visuals)
            if (v.m_id == id)
                return &v;
        return nullptr;
    }

    /// Whether the made effect name `id` is `original` or a copy of it (an attach's scale makes copies: same model).
    bool IsNameOrCopy(const spellvisual::Built& b, int32_t id, int32_t original)
    {
        if (id == original)
            return true;
        const std::string* path = nullptr;
        for (size_t i = 0; i < b.names.size(); ++i)
            if (b.names[i].m_id == original)
                path = &b.paths[i];
        for (size_t i = 0; path && i < b.names.size(); ++i)
            if (b.names[i].m_id == id)
                return b.paths[i] == *path;
        return false;
    }

    const SpellVisualKitRec* Kit(const spellvisual::Built& b, int32_t id)
    {
        for (const SpellVisualKitRec& k : b.kits)
            if (k.m_id == id)
                return &k;
        return nullptr;
    }

    const SpellVisualKitModelAttachRec* Attach(const spellvisual::Built& b, int32_t id)
    {
        for (const SpellVisualKitModelAttachRec& a : b.attaches)
            if (a.m_id == id)
                return &a;
        return nullptr;
    }

    void Run(const char* dir)
    {
        std::vector<uint8_t> files[RetailTables::Count];
        for (int i = 0; i < RetailTables::Count; ++i)
            files[i] = FileIn(dir, RetailTables::FileName(static_cast<RetailTables::Index>(i)));
        RetailTables t;
        std::string error;
        Check(t.LoadBytes(files, &error) && t.HasAnimSegments() && t.HasAnimData() && t.HasPositioners(),
              ("the retail tables decode, with AnimKitSegment, AnimationData and the positioners " + error).c_str());
        Check(spellvisual::PositionerAttachment(t, 23) == 21 && spellvisual::PositionerAttachment(t, 24) == 22 &&
                  spellvisual::PositionerAttachment(t, 251) == 38 && spellvisual::PositionerAttachment(t, 21) == 19,
              "positioners 23, 24, 251, 21 start on the unit's attachments 21, 22, 38, 19");

        spellvisual::Built b;
        spellvisual::Build(t, &ModelName, b);
        const spellvisual::Lost& l = b.lost;
        std::printf("     %zu visuals, %zu kits; animations: %u from an AnimKit's first segment, %u through fallbacks, %u "
                    "not carried; attaches: %u by positioner, %u virtual 56, %u positioners not carried; moments: %u "
                    "kits joined, %u channels from the precast, %u area models\n",
                    b.visuals.size(), b.kits.size(), l.animSegments, l.animFallbacks, l.animKits, l.positionedAttaches,
                    l.virtualAttaches, l.positioners, l.mergedKits, l.channelsFromPrecast, l.areaModels);

        // Fireball 182402: precast kit 265660 (AnimKit 13465, segment AnimID 51), cast kit 265662 (13464, 53): the
        // client's Fireball (visual 67) plays 51 and 53 too.
        const SpellVisualKitRec* precast = Kit(b, 265660);
        const SpellVisualKitRec* cast = Kit(b, 265662);
        Check(precast && precast->m_animID == 51 && cast && cast->m_animID == 53,
              "182402 (Fireball): precast animation 51, cast 53 (their AnimKit's first segment)");
        const SpellVisualKitModelAttachRec* fireCast = Attach(b, 619610);
        Check(fireCast && fireCast->m_attachmentID == 38, "182402: the cast hands' attach on 38 (retail's virtual 56)");

        // Blizzard 64981.
        const SpellVisualRec* blizzard = Visual(b, 64981);
        Check(blizzard && blizzard->m_precastKit == 81014 && blizzard->m_channelKit == 81014 &&
                  blizzard->m_castKit == 81016 && blizzard->m_persistentAreaKit == 88083,
              "64981 (Blizzard): precast 81014 also its channel kit, cast 81016, persistent area 88083");
        const SpellVisualKitModelAttachRec* left = Attach(b, 342905);
        const SpellVisualKitModelAttachRec* right = Attach(b, 342904);
        Check(left && left->m_attachmentID == 21 && right && right->m_attachmentID == 22,
              "64981: the cast hand effects on the hands (positioners 23 -> 21, 24 -> 22), not the feet");
        const SpellVisualKitRec* area = Kit(b, 88083);
        Check(area && IsNameOrCopy(b, area->m_worldEffect, 29840),
              "64981: the persistent area kit draws cfx_mage_blizzard_areabase (effect name 29840, or its copy at the "
              "attach's scale) as its world effect");

        // Shadow Bolt 77979: the cast kit's attach, positioner 251 (the unit's 38).
        const SpellVisualKitModelAttachRec* bolt = Attach(b, 373823);
        Check(bolt && bolt->m_attachmentID == 38, "77979 (Shadow Bolt): the cast effect on 38 (SpellHandDirected)");

        // Every fix off: the rows without the fixes.
        spellvisual::Options off;
        off.anims = off.attachments = off.moments = false;
        spellvisual::Built before;
        spellvisual::Build(t, &ModelName, before, off);
        const SpellVisualKitRec* precastOff = Kit(before, 265660);
        const SpellVisualKitModelAttachRec* rightOff = Attach(before, 342904);
        const SpellVisualRec* blizzardOff = Visual(before, 64981);
        const SpellVisualKitRec* areaOff = Kit(before, 88083);
        Check(precastOff && precastOff->m_animID == -1 && rightOff && rightOff->m_attachmentID == -1 && blizzardOff &&
                  blizzardOff->m_channelKit == 0 && areaOff && areaOff->m_worldEffect == 0 && before.lost.extraKits > 0,
              "RetailSpellAnimations, RetailSpellAttachments, RetailSpellMoments off: the rows without the fixes");

        // The lone kits (no visual of the reference reaches them), the read emotes' props: 29521 (483
        // STATE_READ, 762, 744), 41419 (588 STATE_READ_AND_TALK), 87335 (715): the scroll on 22 (attaches 17577,
        // 28273, 352400). Their name 8860 (player_scroll_animated) is named by visuals' kits too; the effect name an
        // attach points to carries the attach's scale (at 1 for the scroll). The scales carried by names are tested on
        // an export (EmotePropKitsTest) and on made-up tables (SpellVisualScalesTest).
        {
            spellvisual::Options few;
            few.loneKitWanted = [](uint32_t id) { return id == 29521 || id == 41419 || id == 87335 || id == 84024; };
            spellvisual::Built props;
            spellvisual::Build(t, &ModelName, props, few);
            const SpellVisualKitModelAttachRec* scroll = Attach(props, 17577);
            const SpellVisualKitModelAttachRec* talk = Attach(props, 28273);
            const SpellVisualKitModelAttachRec* chair = Attach(props, 352400);
            std::printf("     lone kits: %u made; attach scales: %u names given them, %u name copies, %u not carried\n",
                        props.lost.loneKits, props.lost.foldedNames, props.lost.scaleCopies, props.lost.unscaledAttaches);
            Check(Kit(props, 29521) && Kit(props, 41419) && Kit(props, 87335) && props.lost.loneKits == 3,
                  "RetailLoneKits: the three lone kits chosen made (84024, which a visual reaches, not as a lone one)");
            Check(scroll && scroll->m_parentSpellVisualKitID == 29521 && scroll->m_attachmentID == 22 && talk &&
                      talk->m_parentSpellVisualKitID == 41419 && chair && chair->m_parentSpellVisualKitID == 87335,
                  "the read emotes' scroll attaches, on 22");
            const SpellVisualEffectNameRec* scrollName = nullptr;
            for (const SpellVisualEffectNameRec& n : props.names)
                if (scroll && n.m_id == scroll->m_spellVisualEffectNameID)
                    scrollName = &n;
            Check(scrollName && scrollName->m_scale == 1.0f, "the scroll attach's effect name (8860) is at scale 1");

            spellvisual::Options none;
            none.loneKits = false;
            spellvisual::Built off;
            spellvisual::Build(t, &ModelName, off, none);
            Check(!Kit(off, 29521) && !Attach(off, 17577) && off.lost.loneKits == 0,
                  "RetailLoneKits off: no kit beyond what the visuals reach");
        }

        // Without the optional tables: no segment, no fallback, no positioner.
        for (RetailTables::Index i : { RetailTables::AnimSegment, RetailTables::AnimData, RetailTables::Positioner })
            files[i].clear();
        RetailTables none;
        Check(none.LoadBytes(files, &error) && !none.HasAnimSegments() && !none.HasAnimData() && !none.HasPositioners(),
              "without AnimKitSegment, AnimationData and Positioner the visual tables still load");
        spellvisual::Built without;
        spellvisual::Build(none, &ModelName, without);
        const SpellVisualKitRec* precastNone = Kit(without, 265660);
        const SpellVisualKitModelAttachRec* rightNone = Attach(without, 342904);
        Check(precastNone && precastNone->m_animID == -1 && rightNone && rightNone->m_attachmentID == -1,
              "without them: the AnimKit animation and the positioned attach not carried");
    }
}

int main()
{
    const char* dir = std::getenv("WXL_DB2_MISSILE_RETAIL");
    if (!dir || !*dir || FileIn(dir, "spellvisual.db2").empty())
    {
        std::printf("skipped: set WXL_DB2_MISSILE_RETAIL (the retail spell visual tables)\n");
        return 77;
    }
    Run(dir);
    return test::Result();
}
