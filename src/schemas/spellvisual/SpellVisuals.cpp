// SPDX-License-Identifier: GPL-3.0-or-later
// The client's rows the retail spell visual tables make: Build's order of work, and the effect names.

#include "SpellVisuals.hpp"

#include "SpellVisualBuilder.hpp"

#include "tables/TableTexts.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

namespace wxl_db2::spellvisual
{
    namespace
    {
        /// A table's rows by their relationship key, each list by row id.
        std::unordered_map<uint32_t, std::vector<const wdc5::Row*>> ByParent(const Table& t)
        {
            std::unordered_map<uint32_t, std::vector<const wdc5::Row*>> out;
            for (const wdc5::Row& r : t.Rows())
                out[r.parentId].push_back(&r);
            for (auto& [parent, rows] : out)
                std::sort(rows.begin(), rows.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
            return out;
        }
    }

    Builder::Builder(const RetailTables& tables, ModelNameFn nameFn, Built& built, const Options& opts)
        : t(tables), name(nameFn), out(built), options(opts), lost(built.lost),
          visuals(tables[RetailTables::Visual]), kitTable(tables[RetailTables::Kit]),
          attachTable(tables[RetailTables::ModelAttach]), nameTable(tables[RetailTables::EffectName]),
          animTable(tables[RetailTables::Anim]), missileTable(tables[RetailTables::Missile]),
          events(ByParent(tables[RetailTables::Event])), effects(ByParent(tables[RetailTables::KitEffect])),
          missiles(opts.missiles && tables.HasMissiles()),
          segmentTable(tables[RetailTables::AnimSegment]), animDataTable(tables[RetailTables::AnimData]),
          bySegment(opts.anims && tables.HasAnimSegments()), byFallback(opts.anims && tables.HasAnimData()),
          segmentsOf(bySegment ? ByParent(segmentTable) : RowsByParent{}),
          missileSets(missiles ? ByParent(missileTable) : RowsByParent{})
    {
        out = Built{};
    }

    void Builder::Names()
    {
        // The effect names the attaches name: the model's path; the name is the model's (the client's own name
        // replaces it for an id the client holds: tables/SpellVisualTables).
        std::sort(nameOrder.begin(), nameOrder.end());
        for (uint32_t id : nameOrder)
        {
            const wdc5::Row* r = nameTable.Find(id);
            if (!r)
            {
                ++lost.missingRows;
                continue;
            }
            const uint32_t model = nameTable.Value(*r, "ModelFileDataID");
            char path[260] = {};
            if (model)
            {
                if (!name)
                    std::snprintf(path, sizeof path, "fdid\\%u.m2", model), ++lost.unnamedModels;
                else if (!name(model, path, sizeof path))
                    ++lost.unnamedModels;
            }
            else
                ++lost.modellessNames;
            std::string label = path;
            if (const size_t slash = label.find_last_of("\\/"); slash != std::string::npos)
                label.erase(0, slash + 1);
            if (const size_t dot = label.rfind('.'); dot != std::string::npos)
                label.erase(dot);
            gen::SpellVisualEffectNameRec n{};
            n.m_id = static_cast<int32_t>(id);
            n.m_areaEffectSize = AsFloat(nameTable.Value(*r, "EffectRadius"));
            n.m_scale = AsFloat(nameTable.Value(*r, "Scale"));
            n.m_minAllowedScale = AsFloat(nameTable.Value(*r, "MinAllowedScale"));
            n.m_maxAllowedScale = AsFloat(nameTable.Value(*r, "MaxAllowedScale"));
            // Card 830: the scale of the lone kits' attaches naming it, all of one (the crate 84024 at 0.5, the barrel
            // 84020 at 0.6): the client's scale = AttachedEffectScale x Scale, held within Min/MaxAllowedScale of the
            // attachment's world scale (CEffect::UpdateAttachment 0x006F8C50); the three multiplied keep that window
            // around the scaled model (DEVINÉ: retail applies the attach's scale after its window).
            if (const auto it = nameScales.find(id); it != nameScales.end())
            {
                const NameScale& ns = it->second;
                if (ns.any && !ns.reached && ns.agree && ns.scale != 1.0f && ns.scale > 0.0f)
                {
                    n.m_scale *= ns.scale;
                    n.m_minAllowedScale *= ns.scale;
                    n.m_maxAllowedScale *= ns.scale;
                    ++lost.foldedScales;
                    lost.scaledAttaches -= ns.scaled;
                }
            }
            out.names.push_back(n);
            out.paths.push_back(path);
            out.labels.push_back(label);
        }
        for (size_t i = 0; i < out.names.size(); ++i)
        {
            out.names[i].m_fileName = tables::FieldOf(out.paths[i].c_str());
            out.names[i].m_name = tables::FieldOf(out.labels[i].c_str());
        }
    }

    void Build(const RetailTables& t, ModelNameFn name, Built& out, const Options& options)
    {
        Builder builder(t, name, out, options);
        builder.Visuals();
        builder.LoneKits();
        builder.Kits();
        builder.Names();

        // The kits are made in the order the visuals name them: by id, as the tables' own rows.
        std::sort(out.kits.begin(), out.kits.end(), [](const auto& a, const auto& b) { return a.m_id < b.m_id; });
        std::sort(out.attaches.begin(), out.attaches.end(), [](const auto& a, const auto& b) { return a.m_id < b.m_id; });
    }
}
