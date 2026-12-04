// SPDX-License-Identifier: GPL-3.0-or-later
// The retail weapon enchantment visual rows joined to the client's own table objects, the retail row winning.

#include "tables/ItemVisualTables.hpp"

#include "io/ClientFile.hpp"
#include "names/PackNames.hpp"
#include "schemas/itemvisual/ItemVisuals.hpp"
#include "tables/TableTexts.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        using namespace client;

        constexpr size_t kCount = static_cast<size_t>(ItemVisualTable::Count);

        // When ItemVisuals or SpellItemEnchantment loads first (the client loads ItemVisualEffects first, so never):
        // the first ItemVisualEffects id made. Guessed: far past the client's own (its file's ids reach 215).
        constexpr int32_t kFallbackFirstEffect = 65536;

        constexpr Bound kIdOnly[] = { { 0, Kind::Id, 0, 0, Cast::Copy } };
        constexpr Bound kEffectTexts[] = {
            { 0, Kind::Id, 0, 0, Cast::Copy },
            { offsetof(ItemVisualEffectsRec, m_model), Kind::String, 0, 0, Cast::Copy },
        };
        constexpr Bound kEnchantmentTexts[] = {
            { 0, Kind::Id, 0, 0, Cast::Copy },
            { offsetof(SpellItemEnchantmentRec, m_name), Kind::String, 0, 0, Cast::Copy },
        };

        // The joins: the built rows replace the client's of their ids (retailWins). `file` names the retail table each
        // table's rows come from (ItemVisualEffects: made from ItemVisuals' models).
        const TableBinding kBindings[kCount] = {
            { "ItemVisualEffects", "DBFilesClient\\ItemVisuals.db2", 0, sizeof(ItemVisualEffectsRec), {}, kEffectTexts, {},
              {}, 0, true },
            { "ItemVisuals", "DBFilesClient\\ItemVisuals.db2", 0, sizeof(ItemVisualsRec), {}, kIdOnly, {}, {}, 0, true },
            { "SpellItemEnchantment", "DBFilesClient\\SpellItemEnchantment.db2", 0, sizeof(SpellItemEnchantmentRec), {},
              kEnchantmentTexts, {}, {}, 0, true },
        };
        Report g_reports[kCount];
        bool g_on = true;
        uint32_t g_maxEmitters = 15;
        bool g_read = false;
        bool g_have = false;
        itemvisual::RetailTables g_tables;
        itemvisual::Built g_built;
        LogFn g_log = nullptr;

        size_t Index(ItemVisualTable t) { return static_cast<size_t>(t); }

        void Log(bool warning, const char* text)
        {
            if (g_log)
                g_log(warning, text);
        }

        ClientTable View(void* db)
        {
            // Every WowClientDB<T> has one layout (ItemVisualRecords.hpp): any record type gives the same view.
            auto* d = static_cast<WowClientDB_ItemVisual<ItemVisualsRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        /// The client's row of `id` in a table it loaded, or null.
        template <class R>
        const R* ClientRow(void* db, int32_t id)
        {
            auto* d = static_cast<WowClientDB_ItemVisual<R>*>(db);
            if (!d->m_loaded || !d->m_recordsById || d->m_numRecords <= 0 || id < d->m_minID || id > d->m_maxID)
                return nullptr;
            return d->m_recordsById[id - d->m_minID];
        }

        bool ModelName(uint32_t id, std::string& out)
        {
            const char* name = names::Name(id);
            if (!name)
                return false;
            out = name;
            return true;
        }

        itemvisual::ModelInfo Weigh(const std::string& path)
        {
            itemvisual::ModelInfo info;
            std::vector<uint8_t> bytes;
            if (!ReadArchiveFile(path, bytes))
                return info;
            info.found = true;
            uint32_t emitters = 0;
            if (itemvisual::CountEmitters(bytes.data(), bytes.size(), emitters))
                info.emitters = emitters;
            return info;
        }

        /// The retail tables, read and translated once. `firstEffect`: the first ItemVisualEffects id to make.
        void Read(int32_t firstEffect)
        {
            if (g_read)
                return;
            g_read = true;
            if (!g_on)
            {
                Log(false, "item visuals: retail rows off (RetailItemVisuals): the client's own tables");
                return;
            }
            std::string error;
            if (!g_tables.Load(&error))
            {
                char text[320];
                std::snprintf(text, sizeof text, "item visuals: no retail tables (%s): the client's own ItemVisualEffects, "
                              "ItemVisuals and SpellItemEnchantment", error.c_str());
                Log(false, text);
                return;
            }
            itemvisual::Options options;
            options.maxEmitters = g_maxEmitters;
            options.firstEffectId = firstEffect;
            itemvisual::Build(g_tables, &ModelName, &Weigh, options, g_built);
            g_have = true;
            std::vector<uint32_t> weights = g_built.visualEmitters;
            std::sort(weights.begin(), weights.end());
            const itemvisual::Lost& l = g_built.lost;
            char text[700];
            std::snprintf(text, sizeof text, "item visuals: %zu visuals, %zu effect models (ItemVisualEffects %d..%d) made "
                          "from the retail tables; emitters a visual: median %u, most %u (limit %u%s); not carried: %u "
                          "visuals without a model of their own (kits only), %u visuals over the limit (the client's row of "
                          "their id stays), %u visuals none of whose models loads; %u model slots no name table names, %u "
                          "model slots whose file the archives lack (slots left empty); %zu retail enchantments read",
                          g_built.visuals.size(), g_built.effects.size(), firstEffect,
                          firstEffect + int32_t(g_built.effects.size()) - 1, weights.empty() ? 0u : weights[weights.size() / 2],
                          weights.empty() ? 0u : weights.back(), g_maxEmitters, g_maxEmitters ? "" : ": none",
                          l.modelless, l.heavy, l.emptyVisuals, l.unnamedModels, l.absentModels,
                          g_built.enchantments.size());
            Log(false, text);
        }

        /// A copy of rows in the client's allocator (JoinRows takes it over).
        template <class R>
        uint8_t* Copy(const std::vector<R>& rows, const char* file, int32_t line)
        {
            if (rows.empty())
                return nullptr;
            auto* p = static_cast<uint8_t*>(wxl::game::Native<off::SMemAllocFn>(off::SMemAlloc)(sizeof(R) * rows.size(),
                                                                                              file, line, 0));
            if (p)
                std::memcpy(p, rows.data(), sizeof(R) * rows.size());
            return p;
        }

        /// The enchantment rows of the join: the client's row with the retail visual where they differ, and the
        /// retail rows of ids the client lacks that name a visual (their name and visual alone).
        std::vector<SpellItemEnchantmentRec> Enchantments(void* db)
        {
            std::vector<SpellItemEnchantmentRec> rows;
            uint32_t changed = 0, added = 0, same = 0, unseen = 0;
            std::string ids;
            for (const itemvisual::Enchantment& e : g_built.enchantments)
            {
                if (const SpellItemEnchantmentRec* own = ClientRow<SpellItemEnchantmentRec>(db, e.id))
                {
                    if (own->m_itemVisual == e.itemVisual)
                    {
                        ++same;
                        continue;
                    }
                    SpellItemEnchantmentRec r = *own;
                    r.m_itemVisual = e.itemVisual;
                    if (!r.m_name)
                        r.m_name = FieldOf("");
                    rows.push_back(r);
                    if (++changed <= 12)
                    {
                        char one[48];
                        std::snprintf(one, sizeof one, "%s%d (%d -> %d)", ids.empty() ? "" : ", ", e.id, own->m_itemVisual,
                                      e.itemVisual);
                        ids += one;
                    }
                }
                else if (e.itemVisual)
                {
                    SpellItemEnchantmentRec r{};
                    r.m_id = e.id;
                    r.m_name = FieldOf(e.name);
                    r.m_itemVisual = e.itemVisual;
                    rows.push_back(r);
                    ++added;
                }
                else
                    ++unseen;
            }
            char text[700];
            std::snprintf(text, sizeof text, "item visuals: SpellItemEnchantment: %u ids of the client's take the retail "
                          "visual%s%s%s, %u keep theirs (the same), %u retail ids added with their name and visual alone, "
                          "%u retail ids without a visual the client lacks left out", changed, changed ? " (" : "",
                          ids.c_str(), changed > 12 ? ", ...)" : (changed ? ")" : ""), same, added, unseen);
            Log(false, text);
            return rows;
        }
    }

    void SetRetailItemVisuals(bool on, uint32_t maxEmitters)
    {
        g_on = on;
        g_maxEmitters = maxEmitters;
    }

    void ResetItemVisuals()
    {
        g_read = g_have = false;
        g_tables = itemvisual::RetailTables{};
        g_built = itemvisual::Built{};
        for (Report& r : g_reports)
            r = Report{};
    }

    void JoinItemVisualTable(ItemVisualTable table, void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        int32_t firstEffect = kFallbackFirstEffect;
        if (table == ItemVisualTable::ItemVisualEffects)
        {
            auto* d = static_cast<WowClientDB_ItemVisual<ItemVisualEffectsRec>*>(db);
            firstEffect = d->m_loaded && d->m_numRecords > 0 ? d->m_maxID + 1 : 1;
        }
        Read(firstEffect);
        if (!g_have)
            return;
        const ClientTable view = View(db);
        const TableBinding& binding = kBindings[Index(table)];
        Report& report = g_reports[Index(table)];
        uint8_t* rows = nullptr;
        uint32_t count = 0;
        switch (table)
        {
            case ItemVisualTable::ItemVisualEffects:
                rows = Copy(g_built.effects, file, line), count = uint32_t(g_built.effects.size());
                break;
            case ItemVisualTable::ItemVisuals:
                rows = Copy(g_built.visuals, file, line), count = uint32_t(g_built.visuals.size());
                break;
            case ItemVisualTable::SpellItemEnchantment:
            {
                const std::vector<SpellItemEnchantmentRec> built = Enchantments(db);
                rows = Copy(built, file, line), count = uint32_t(built.size());
                break;
            }
            default:
                return;
        }
        if (count && !rows)
        {
            Log(true, "item visuals: no memory for the retail rows: the client's own table stays");
            return;
        }
        JoinRows(binding, view, stringBytes, rows, count, file, line, report);
        // The enchantments are the last of the three: the tables read are no longer needed.
        if (table == ItemVisualTable::SpellItemEnchantment)
        {
            g_built.enchantments.clear();
            g_built.enchantments.shrink_to_fit();
            g_tables = itemvisual::RetailTables{};
        }
    }

    const Report& ItemVisualTableReport(ItemVisualTable table) { return g_reports[Index(table)]; }

    const char* ItemVisualTableName(ItemVisualTable table) { return kBindings[Index(table)].table; }

    void SetItemVisualLog(LogFn log)
    {
        g_log = log;
        SetJoinLog(log);
    }
}
