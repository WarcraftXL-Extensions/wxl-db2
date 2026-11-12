// SPDX-License-Identifier: GPL-3.0-or-later
// The retail weapon enchantment visual tables: declarations, and the client's rows they make.

#include "ItemVisuals.hpp"

#include <algorithm>
#include <cstring>
#include <map>
#include <unordered_map>

namespace wxl_db2::itemvisual
{
    namespace
    {
        // The 12.1.7 layouts (WoWDBDefs): the id in the id list. ItemVisuals 4D7EF22C.
        constexpr Field kVisualFields[] = { { "SpellVisualKitId1" }, { "SpellVisualKitId2" }, { "ModelFileID", 5 } };
        // SpellItemEnchantment 952B72B2.
        constexpr Field kEnchantmentFields[] = {
            { "Name_lang", 1, true }, { "HordeName_lang", 1, true }, { "Duration" }, { "Charges" }, { "Effect", 3 },
            { "EffectPointsMin", 3 }, { "EffectArg", 3 }, { "Flags" }, { "EffectScalingPoints", 3 }, { "ScalingClass" },
            { "ScalingClassRestricted" }, { "Condition_ID" }, { "RequiredSkillID" }, { "RequiredSkillRank" },
            { "MinLevel" }, { "MaxLevel" }, { "IconFileDataID" }, { "ItemLevelMin" }, { "ItemLevelMax" },
            { "TransmogUseConditionID" }, { "TransmogCost" }, { "ItemSquishEraID" }, { "ItemVisual" }, { "ItemLevel" },
        };

        constexpr Definition kDefinitions[RetailTables::Count] = {
            { "itemvisuals", "itemvisuals.db2", 0, kVisualFields },
            { "spellitemenchantment", "spellitemenchantment.db2", 0, kEnchantmentFields },
        };

        // Above this, a value read from a FileDataID column is not an id (as wowkit reads them).
        constexpr uint32_t kMaxFileDataId = 8000000;

        // The M2 header (wowdev M2, version 264 and later: no views array, num_skin_profiles at 0x44): the ribbon
        // emitters' M2Array at 0x120, the particle emitters' at 0x128 (count first).
        constexpr size_t kRibbonCount = 0x120, kParticleCount = 0x128, kHeaderNeed = 0x130;

        uint32_t U32(const uint8_t* p)
        {
            uint32_t v;
            std::memcpy(&v, p, 4);
            return v;
        }
    }

    const char* RetailTables::FileName(Index i) { return kDefinitions[i].filename.data(); }

    bool RetailTables::Load(std::string* error)
    {
        for (int i = 0; i < Count; ++i)
            if (!m_tables[i].Load(kDefinitions[i], error))
            {
                for (Table& t : m_tables)
                    t = Table{};
                return false;
            }
        return true;
    }

    bool RetailTables::LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error)
    {
        for (int i = 0; i < Count; ++i)
            if (!m_tables[i].LoadBytes(kDefinitions[i], files[i].data(), files[i].size(), error))
                return false;
        return true;
    }

    bool CountEmitters(const uint8_t* bytes, size_t size, uint32_t& emitters)
    {
        // A chunked file (MD21 and others): the MD20 data is the MD21 chunk's body.
        const uint8_t* md20 = nullptr;
        size_t left = 0;
        if (size >= 4 && std::memcmp(bytes, "MD20", 4) == 0)
            md20 = bytes, left = size;
        else
            for (size_t at = 0; at + 8 <= size;)
            {
                const uint32_t length = U32(bytes + at + 4);
                if (std::memcmp(bytes + at, "MD21", 4) == 0)
                {
                    md20 = bytes + at + 8;
                    left = std::min<size_t>(length, size - at - 8);
                    break;
                }
                if (length > size - at - 8)
                    break;
                at += 8 + size_t(length);
            }
        if (!md20 || left < kHeaderNeed || std::memcmp(md20, "MD20", 4) != 0 || U32(md20 + 4) < 264)
            return false;
        emitters = U32(md20 + kRibbonCount) + U32(md20 + kParticleCount);
        return true;
    }

    void Build(const RetailTables& t, const ModelNameFn& name, const ModelInfoFn& info, const Options& options, Built& out)
    {
        out = Built{};
        const Table& visuals = t[RetailTables::Visuals];
        const Table& enchantments = t[RetailTables::Enchantments];
        const size_t models = visuals.FieldIndex("ModelFileID");

        // Each model once: its path and weight (a FileDataID no table names, or a file the archives lack, gives none).
        struct Model
        {
            bool usable = false;
            uint32_t emitters = 0;
            std::string path;
        };
        std::unordered_map<uint32_t, Model> seen;
        const auto model = [&](uint32_t fdid) -> const Model& {
            auto [it, fresh] = seen.try_emplace(fdid);
            if (fresh)
            {
                Model& m = it->second;
                if (!name(fdid, m.path))
                    ++out.lost.unnamedModels;
                else if (const ModelInfo i = info(m.path); !i.found)
                    ++out.lost.absentModels;
                else
                    m.usable = true, m.emitters = i.emitters;
            }
            return it->second;
        };

        // The visuals by id: the slots' models, the weight over the five slots.
        std::vector<const wdc5::Row*> rows;
        for (const wdc5::Row& r : visuals.Rows())
            rows.push_back(&r);
        std::sort(rows.begin(), rows.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
        std::map<uint32_t, int32_t> effectOf; // FileDataID -> ItemVisualEffects id, by FileDataID
        struct Kept
        {
            int32_t id;
            uint32_t fdid[5];
            uint32_t emitters;
        };
        std::vector<Kept> kept;
        for (const wdc5::Row* r : rows)
        {
            Kept k{static_cast<int32_t>(r->id), {}, 0};
            bool any = false, drawn = false;
            for (size_t slot = 0; slot < 5; ++slot)
            {
                const uint32_t fdid = visuals.Value(*r, models, slot);
                if (!fdid || fdid >= kMaxFileDataId)
                    continue;
                any = true;
                const Model& m = model(fdid);
                if (!m.usable)
                    continue;
                k.fdid[slot] = fdid;
                k.emitters += m.emitters;
                drawn = true;
            }
            if (!any)
            {
                ++out.lost.modelless;
                continue;
            }
            if (!drawn)
            {
                ++out.lost.emptyVisuals;
                continue;
            }
            if (options.maxEmitters && k.emitters > options.maxEmitters)
            {
                ++out.lost.heavy;
                continue;
            }
            for (uint32_t f : k.fdid)
                if (f)
                    effectOf.emplace(f, 0);
            kept.push_back(k);
        }

        // One ItemVisualEffects row per model, in FileDataID order, ids after the client's own.
        int32_t next = options.firstEffectId;
        for (auto& [fdid, id] : effectOf)
        {
            id = next++;
            out.effects.push_back({id, nullptr});
            out.paths.push_back(seen[fdid].path);
        }
        for (size_t i = 0; i < out.effects.size(); ++i)
            out.effects[i].m_model = out.paths[i].c_str();

        for (const Kept& k : kept)
        {
            gen::ItemVisualsRec v{};
            v.m_id = k.id;
            for (size_t slot = 0; slot < 5; ++slot)
                v.m_slot[slot] = k.fdid[slot] ? effectOf[k.fdid[slot]] : 0;
            out.visuals.push_back(v);
            out.visualEmitters.push_back(k.emitters);
        }

        // The enchantments, by id.
        const size_t visual = enchantments.FieldIndex("ItemVisual");
        for (const wdc5::Row& r : enchantments.Rows())
        {
            Enchantment e;
            e.id = static_cast<int32_t>(r.id);
            e.itemVisual = static_cast<int32_t>(enchantments.Value(r, visual) & 0xFFFF);
            const char* text = enchantments.String(r, "Name_lang");
            e.name = text ? text : "";
            out.enchantments.push_back(e);
        }
        std::sort(out.enchantments.begin(), out.enchantments.end(),
                  [](const Enchantment& a, const Enchantment& b) { return a.id < b.id; });
    }
}
