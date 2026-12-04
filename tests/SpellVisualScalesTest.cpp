// SPDX-License-Identifier: GPL-3.0-or-later
// The scale of a model attach on made-up retail spell visual tables (no game data). The client's attach has no scale
// field, so Build points each attach of a scale other than 1 to an effect name that carries it:
//  - every attach naming a name agrees, and nothing else uses it: the name itself takes the scale (no copy);
//  - an attach at 1 shares the name, or a projectile names it, or the client's own table holds its id: a copy with a
//    new id, the original untouched;
//  - two scales on one name: one copy each, attaches of one scale sharing theirs;
//  - the ids of the copies are past the retail table's and the client's, in the order of (name id, scale), so a rebuild
//    gives the same ids, and they stay within what the client's index by id may span;
//  - the same for a kit a visual reaches as for a lone kit, and an area kit's world effect follows its attach.

#include "catalog/gen/SpellVisual.gen.hpp"
#include "catalog/gen/SpellVisualAnim.gen.hpp"
#include "catalog/gen/SpellVisualEffectName.gen.hpp"
#include "catalog/gen/SpellVisualEvent.gen.hpp"
#include "catalog/gen/SpellVisualKit.gen.hpp"
#include "catalog/gen/SpellVisualKitEffect.gen.hpp"
#include "catalog/gen/SpellVisualKitModelAttach.gen.hpp"
#include "schemas/spellvisual/SpellVisuals.hpp"

#include "Check.hpp"
#include "Wdc5Writer.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using namespace wxl_db2::client;
    using spellvisual::RetailTables;
    using test::Check;
    using test::wdc5w::Row;

    uint32_t F(float v) { return std::bit_cast<uint32_t>(v); }
    bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

    bool ModelName(uint32_t id, char* out, uint32_t size)
    {
        std::snprintf(out, size, "fdid\\%u.m2", id);
        return false;
    }

    using Values = std::initializer_list<std::pair<std::string_view, uint32_t>>;

    /// A row of a table: the values by field name (the first element of an array), the rest zero.
    Row MakeRow(const Definition& table, uint32_t id, Values values, uint32_t parent = 0)
    {
        Row row;
        row.id = id;
        row.parent = parent;
        size_t total = 0;
        for (const Field& f : table.fields)
            total += std::max<uint16_t>(1, f.elements);
        row.values.assign(total, 0);
        for (const auto& [name, value] : values)
        {
            size_t at = 0;
            for (const Field& f : table.fields)
            {
                if (f.name == name)
                {
                    row.values[at] = value;
                    break;
                }
                at += std::max<uint16_t>(1, f.elements);
            }
        }
        return row;
    }

    /// The file of a table: 32 bits an element, any layout hash.
    std::vector<uint8_t> File(const Definition& table, std::vector<Row> rows)
    {
        std::vector<uint16_t> shapes;
        for (const Field& f : table.fields)
            shapes.push_back(std::max<uint16_t>(1, f.elements));
        test::wdc5w::Section section;
        section.rows = std::move(rows);
        return test::wdc5w::Write(0x1234, shapes, std::vector<uint8_t>(shapes.size(), 32), {section});
    }

    struct Attach
    {
        uint32_t id, kit, name;
        float scale;
    };

    // The kits 10..70 are lone kits (no visual reaches them), but 60 (the state kit of visual 1) and 61 (its persistent
    // area kit, by an event).
    constexpr Attach kAttaches[] = {
        {1001, 10, 100, 0.5f},   // 100: one attach: folded
        {2001, 20, 200, 0.5f},   // 200: two attaches at one scale: folded
        {2002, 21, 200, 0.5f},
        {3001, 30, 300, 0.6f},   // 300: an attach at 1 shares it: a copy at 0.6
        {3002, 31, 300, 1.0f},
        {4001, 40, 400, 0.5f},   // 400: two scales: two copies; the area kit's attach shares the 0.5 one
        {4002, 41, 400, 0.6f},
        {4003, 42, 400, 0.5f},
        {5001, 50, 500, 0.0f},   // 500: a scale of 0 is not carried
        {6001, 60, 600, 0.5f},   // 600: a visual's kit: folded as well
        {6101, 61, 400, 0.5f},
        {7001, 70, 700, 0.5f},   // 700: folded, or copied when the client holds the id
    };
    constexpr uint32_t kKits[] = {10, 20, 21, 30, 31, 40, 41, 42, 50, 60, 61, 70};

    void Tables(std::vector<uint8_t> (&files)[RetailTables::Count])
    {
        using namespace catalog;
        files[RetailTables::Visual] = File(kSpellVisualDefinition, {MakeRow(kSpellVisualDefinition, 1, {{"StateKit", 60}})});
        // Event 1 of visual 1: its persistent area kit (StartEvent 9).
        files[RetailTables::Event] = File(kSpellVisualEventDefinition,
            {MakeRow(kSpellVisualEventDefinition, 1, {{"StartEvent", 9}, {"SpellVisualKitID", 61}}, 1)});
        std::vector<Row> kits, effects, attaches, names;
        for (uint32_t kit : kKits)
            kits.push_back(MakeRow(kSpellVisualKitDefinition, kit, {}));
        for (const Attach& a : kAttaches)
        {
            effects.push_back(MakeRow(kSpellVisualKitEffectDefinition, 90000 + a.id, {{"EffectType", 2}, {"Effect", a.id}}, a.kit));
            attaches.push_back(MakeRow(kSpellVisualKitModelAttachDefinition, a.id,
                {{"SpellVisualEffectNameID", a.name}, {"AttachmentID", 22}, {"Scale", F(a.scale)}}));
        }
        for (uint32_t id = 100; id <= 700; id += 100)
            names.push_back(MakeRow(kSpellVisualEffectNameDefinition, id,
                {{"ModelFileDataID", 1000 + id / 100}, {"Scale", F(1.0f)}, {"MinAllowedScale", F(0.5f)},
                 {"MaxAllowedScale", F(2.0f)}}));
        files[RetailTables::Kit] = File(kSpellVisualKitDefinition, kits);
        files[RetailTables::KitEffect] = File(kSpellVisualKitEffectDefinition, effects);
        files[RetailTables::ModelAttach] = File(kSpellVisualKitModelAttachDefinition, attaches);
        files[RetailTables::EffectName] = File(kSpellVisualEffectNameDefinition, names);
        files[RetailTables::Anim] = File(kSpellVisualAnimDefinition, {MakeRow(kSpellVisualAnimDefinition, 1, {})});
    }

    template <class R>
    const R* Find(const std::vector<R>& rows, int32_t id)
    {
        for (const R& r : rows)
            if (r.m_id == id)
                return &r;
        return nullptr;
    }

    int32_t NameOf(const spellvisual::Built& b, uint32_t attach)
    {
        const SpellVisualKitModelAttachRec* a = Find(b.attaches, static_cast<int32_t>(attach));
        return a ? a->m_spellVisualEffectNameID : -1;
    }

    std::string PathOf(const spellvisual::Built& b, int32_t id)
    {
        for (size_t i = 0; i < b.names.size(); ++i)
            if (b.names[i].m_id == id)
                return b.paths[i] + "|" + b.labels[i];
        return {};
    }

    /// Whether name `id` is a copy of `original`: the same model and text, the scale and its window at `scale`.
    bool IsCopy(const spellvisual::Built& b, int32_t id, int32_t original, float scale)
    {
        const SpellVisualEffectNameRec* n = Find(b.names, id);
        return n && id != original && !PathOf(b, id).empty() && PathOf(b, id) == PathOf(b, original) && Near(n->m_scale, scale) &&
               Near(n->m_minAllowedScale, 0.5f * scale) && Near(n->m_maxAllowedScale, 2.0f * scale);
    }

    /// Whether name `id` is unchanged: scale 1, window 0.5..2.
    bool Untouched(const spellvisual::Built& b, int32_t id)
    {
        const SpellVisualEffectNameRec* n = Find(b.names, id);
        return n && Near(n->m_scale, 1.0f) && Near(n->m_minAllowedScale, 0.5f) && Near(n->m_maxAllowedScale, 2.0f);
    }

    bool Folded(const spellvisual::Built& b, int32_t id, float scale)
    {
        const SpellVisualEffectNameRec* n = Find(b.names, id);
        return n && Near(n->m_scale, scale) && Near(n->m_minAllowedScale, 0.5f * scale) &&
               Near(n->m_maxAllowedScale, 2.0f * scale);
    }

    bool Same(const spellvisual::Built& a, const spellvisual::Built& b)
    {
        if (a.names.size() != b.names.size() || a.attaches.size() != b.attaches.size())
            return false;
        for (size_t i = 0; i < a.names.size(); ++i)
            if (a.names[i].m_id != b.names[i].m_id || a.names[i].m_scale != b.names[i].m_scale || a.paths[i] != b.paths[i])
                return false;
        for (size_t i = 0; i < a.attaches.size(); ++i)
            if (a.attaches[i].m_id != b.attaches[i].m_id ||
                a.attaches[i].m_spellVisualEffectNameID != b.attaches[i].m_spellVisualEffectNameID)
                return false;
        return true;
    }

    void Run()
    {
        std::vector<uint8_t> files[RetailTables::Count];
        Tables(files);
        RetailTables t;
        std::string error;
        Check(t.LoadBytes(files, &error), ("the made-up tables decode " + error).c_str());

        // The client holds 700 and, far past the retail ids, 5000: the copies start at 5001.
        const std::unordered_set<uint32_t> client = {700, 5000};
        spellvisual::Options options;
        options.clientNames = &client;
        spellvisual::Built b;
        spellvisual::Build(t, &ModelName, b, options);
        const spellvisual::Lost& l = b.lost;
        Check(b.attaches.size() == std::size(kAttaches) && b.names.size() == 7 + 4 && Find(b.kits, 60) && Find(b.kits, 61),
              "every attach made, seven names and four copies");
        Check(l.foldedNames == 3 && l.scaleCopies == 4 && l.unscaledAttaches == 1,
              "three names folded (100, 200, 600), four copies, one attach (scale 0) left unscaled");

        Check(NameOf(b, 1001) == 100 && Folded(b, 100, 0.5f), "100: its only attach at 0.5: the name takes the scale");
        Check(NameOf(b, 2001) == 200 && NameOf(b, 2002) == 200 && Folded(b, 200, 0.5f),
              "200: two attaches at 0.5: the name takes the scale");
        Check(NameOf(b, 6001) == 600 && Folded(b, 600, 0.5f),
              "600: a kit a visual reaches is folded like a lone kit's");
        Check(NameOf(b, 3002) == 300 && Untouched(b, 300) && NameOf(b, 3001) == 5001 && IsCopy(b, 5001, 300, 0.6f),
              "300: an attach at 1 shares it: it stays at 1, the attach at 0.6 points to a copy (5001)");
        Check(NameOf(b, 4001) == 5002 && NameOf(b, 4003) == 5002 && NameOf(b, 4002) == 5003 && Untouched(b, 400) &&
                  IsCopy(b, 5002, 400, 0.5f) && IsCopy(b, 5003, 400, 0.6f),
              "400: two scales: a copy each (5002 at 0.5, 5003 at 0.6), the attaches of one scale share theirs");
        Check(NameOf(b, 5001) == 500 && Untouched(b, 500), "500: a scale of 0 is not carried: the attach on the original");
        Check(NameOf(b, 7001) == 5004 && IsCopy(b, 5004, 700, 0.5f) && Untouched(b, 700),
              "700: the client holds the id: a copy (5004), the original as it is");
        const SpellVisualKitRec* area = Find(b.kits, 61);
        Check(area && area->m_worldEffect == 5002 && NameOf(b, 6101) == 5002,
              "the area kit's world effect is its first attach's name: the copy (5002)");

        // The same tables again: the same ids and rows.
        spellvisual::Built again;
        spellvisual::Build(t, &ModelName, again, options);
        Check(Same(b, again), "a rebuild gives the same ids");

        // Without the client's ids: 700 is folded, the copies start past the retail table's (700).
        spellvisual::Built alone;
        spellvisual::Build(t, &ModelName, alone);
        Check(alone.lost.foldedNames == 4 && alone.lost.scaleCopies == 3 && alone.names.size() == 7 + 3 &&
                  NameOf(alone, 7001) == 700 && Folded(alone, 700, 0.5f) && NameOf(alone, 3001) == 701 &&
                  NameOf(alone, 4001) == 702 && NameOf(alone, 4002) == 703,
              "no client ids: 700 folded, the copies 701, 702, 703 in the order of (name, scale)");
        Check(Find(alone.kits, 61) && Find(alone.kits, 61)->m_worldEffect == 702, "the world effect follows: 702");

        // The index by id of the client's table spans 16 777 216 ids at most: no copy past it, the attaches unscaled.
        const std::unordered_set<uint32_t> edge = {16777214};
        options.clientNames = &edge;
        spellvisual::Built last;
        spellvisual::Build(t, &ModelName, last, options);
        Check(last.lost.scaleCopies == 1 && NameOf(last, 3001) == 16777215 && IsCopy(last, 16777215, 300, 0.6f) &&
                  NameOf(last, 4001) == 400 && NameOf(last, 4002) == 400 && NameOf(last, 4003) == 400 &&
                  last.lost.unscaledAttaches == 1 + 4,
              "the last id the index spans (16 777 215) is given, then none: the attaches of 400 stay unscaled");
        const std::unordered_set<uint32_t> past = {16777215};
        options.clientNames = &past;
        spellvisual::Built none;
        spellvisual::Build(t, &ModelName, none, options);
        Check(none.lost.scaleCopies == 0 && NameOf(none, 3001) == 300 && none.lost.foldedNames == 4 &&
                  none.lost.unscaledAttaches == 1 + 1 + 4,
              "no id left: no copy, the attaches that needed one unscaled (counted), the folds unchanged");
        Check(std::all_of(none.names.begin(), none.names.end(), [](const SpellVisualEffectNameRec& n) { return n.m_id <= 16777215; }),
              "no name has an id the index cannot span");
    }
}

int main()
{
    Run();
    return test::Result();
}
