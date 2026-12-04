// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual rows joined to the client's own table objects, the retail row winning.

#include "tables/SpellVisualTables.hpp"

#include "io/ClientFile.hpp"
#include "names/PackNames.hpp"
#include "schemas/spellvisual/SpellVisuals.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/G.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;
        using namespace client;

        constexpr size_t kCount = static_cast<size_t>(SpellVisualTable::Count);

        // The texts each table holds (SpellVisualEffectName: its name and its model's path); the id first.
        constexpr Bound kIdOnly[] = { { 0, Kind::Id, 0, 0, Cast::Copy } };
        constexpr Bound kNameTexts[] = {
            { 0, Kind::Id, 0, 0, Cast::Copy },
            { offsetof(SpellVisualEffectNameRec, m_name), Kind::String, 0, 0, Cast::Copy },
            { offsetof(SpellVisualEffectNameRec, m_fileName), Kind::String, 0, 0, Cast::Copy },
        };

        // The joins: the retail rows replace the client's of their ids (retailWins). `file` names the retail table
        // each table's rows come from (the visual's are its events' too).
        const TableBinding kBindings[kCount] = {
            { "SpellVisual", "DBFilesClient\\SpellVisual.db2", 0, sizeof(SpellVisualRec), {}, kIdOnly, {}, {}, 0, true },
            { "SpellVisualKit", "DBFilesClient\\SpellVisualKit.db2", 0, sizeof(SpellVisualKitRec), {}, kIdOnly, {}, {}, 0, true },
            { "SpellVisualEffectName", "DBFilesClient\\SpellVisualEffectName.db2", 0, sizeof(SpellVisualEffectNameRec), {},
              kNameTexts, {}, {}, 0, true },
            { "SpellVisualKitModelAttach", "DBFilesClient\\SpellVisualKitModelAttach.db2", 0,
              sizeof(SpellVisualKitModelAttachRec), {}, kIdOnly, {}, {}, 0, true },
        };
        Report g_reports[kCount];
        bool g_on = true;
        bool g_missiles = true;
        bool g_anims = true;
        bool g_attachments = true;
        bool g_moments = true;
        bool g_loneKits = true;
        bool g_read = false;
        bool g_have = false;
        uint32_t g_joined = 0;
        spellvisual::Built g_built;
        std::vector<int32_t> g_kitIds;
        std::unordered_set<int32_t> g_kitSet;
        LogFn g_log = nullptr;

        size_t Index(SpellVisualTable t) { return static_cast<size_t>(t); }

        void Log(bool warning, const char* text)
        {
            if (g_log)
                g_log(warning, text);
        }

        bool ModelName(uint32_t id, char* out, uint32_t size) { return names::NameOr(id, "m2", out, size); }

        /// The ids the client's own SpellVisualEffectName holds, read from its .dbc as the client's load reads it (the
        /// table may not be loaded yet when the retail rows are built). Empty when the client has no such file.
        std::unordered_set<uint32_t> ClientNameIds()
        {
            std::unordered_set<uint32_t> ids;
            std::vector<uint8_t> bytes;
            if (!ReadArchiveFile("DBFilesClient\\SpellVisualEffectName.dbc", bytes) || bytes.size() < 20)
                return ids;
            // WDBC: the signature, then the record count, the field count, the record size, the string block's size.
            uint32_t head[5];
            std::memcpy(head, bytes.data(), sizeof head);
            if (head[0] != 0x43424457u || head[3] < 4 || 20 + uint64_t{head[1]} * head[3] > bytes.size())
                return ids;
            for (uint32_t i = 0; i < head[1]; ++i)
            {
                uint32_t id;
                std::memcpy(&id, bytes.data() + 20 + size_t{i} * head[3], sizeof id);
                ids.insert(id);
            }
            return ids;
        }

        /// Whether the client's SpellMissileMotion (g_spellMissileMotionDB 0x00AD4940) holds a motion: it loads in
        /// StaticDBLoadAll before SpellVisual (0x006343DF, SpellVisual 0x00634434), so the first join finds it loaded.
        bool MotionKnown(uint32_t id)
        {
            // Every WowClientDB<T> has one layout (SpellVisualRecords.hpp).
            const auto* d = reinterpret_cast<const WowClientDB_SpellVisual<SpellVisualRec>*>(off::g_spellMissileMotionDB);
            return d->m_loaded && d->m_recordsById && static_cast<int32_t>(id) >= d->m_minID &&
                   static_cast<int32_t>(id) <= d->m_maxID && d->m_recordsById[static_cast<int32_t>(id) - d->m_minID];
        }

        ClientTable View(void* db)
        {
            // Every WowClientDB<T> has one layout (SpellVisualRecords.hpp): any record type gives the same view.
            auto* d = static_cast<WowClientDB_SpellVisual<SpellVisualRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        /// The retail tables, read and translated once.
        void Read()
        {
            if (g_read)
                return;
            g_read = true;
            if (!g_on)
            {
                Log(false, "spell visuals: retail rows off (RetailSpellVisuals): the client's own tables");
                return;
            }
            // The thirteen tables are held on this stack alone: g_built keeps copies, so they are let go when Read returns.
            spellvisual::RetailTables t;
            std::string error;
            if (!t.Load(&error))
            {
                char text[320];
                std::snprintf(text, sizeof text, "spell visuals: no retail tables (%s): the client's own SpellVisual, "
                              "SpellVisualKit, SpellVisualEffectName and SpellVisualKitModelAttach", error.c_str());
                Log(false, text);
                return;
            }
            spellvisual::Options options;
            options.missiles = g_missiles;
            options.motionKnown = &MotionKnown;
            options.anims = g_anims;
            options.attachments = g_attachments;
            options.moments = g_moments;
            options.loneKits = g_loneKits;
            const std::unordered_set<uint32_t> clientNames = ClientNameIds();
            options.clientNames = &clientNames;
            spellvisual::Build(t, &ModelName, g_built, options);
            g_have = true;
            for (const SpellVisualKitRec& k : g_built.kits)
            {
                g_kitIds.push_back(k.m_id);
                g_kitSet.insert(k.m_id);
            }
            const spellvisual::Lost& l = g_built.lost;
            // The copies of effect names for attach scales are the last names made.
            const int32_t lastCopy = l.scaleCopies ? g_built.names.back().m_id : 0;
            const int32_t firstCopy = l.scaleCopies ? g_built.names[g_built.names.size() - l.scaleCopies].m_id : 0;
            char text[1400];
            std::snprintf(text, sizeof text, "spell visuals: %zu visuals, %zu kits, %zu model attaches, %zu effect names made "
                          "from the retail tables; not carried: %u kits of a filled moment, %u events of no client moment, "
                          "%u missile sets, %u visual flags, %u sounds after a kit's first, %u animations after a kit's "
                          "first, %u animations by AnimKit or past AnimationData, %u procedures, %u camera effects, %u other "
                          "effects, %u attach scales, %u positioners, %u start delays, %u shared attaches, %u ids absent "
                          "from their table, %u names without a model; %u models no name table names (fdid\\<id>.m2); %u origin "
                          "attaches of a state or channel kit on its Base (19); %u kits no visual reaches (RetailLoneKits: the props a unit "
                          "holds); attach scales: %u effect names given their attaches' scale, %u copies of an effect name "
                          "for attaches of another scale (new ids %d..%d)",
                          g_built.visuals.size(), g_built.kits.size(), g_built.attaches.size(), g_built.names.size(),
                          l.extraKits, l.unknownEvents, l.missiles, l.flags, l.extraSounds, l.extraAnims, l.animKits,
                          l.procedures, l.cameras, l.otherEffects, l.unscaledAttaches, l.positioners, l.delayedAttaches,
                          l.sharedAttaches, l.missingRows, l.modellessNames, l.unnamedModels, l.originAttaches, l.loneKits,
                          l.foldedNames, l.scaleCopies, firstCopy, lastCopy);
            Log(false, text);
            if (!g_anims)
                Log(false, "spell visuals: kit animations by AnimKit or past AnimationData off (RetailSpellAnimations)");
            else
            {
                std::snprintf(text, sizeof text, "spell visuals: kit animations (RetailSpellAnimations): %u from their "
                              "AnimKit's first segment (AnimKitSegment %s), %u through the retail AnimationData fallbacks "
                              "(AnimationData %s), %u not carried",
                              l.animSegments, t.HasAnimSegments() ? "read" : "absent", l.animFallbacks,
                              t.HasAnimData() ? "read" : "absent", l.animKits);
                Log(false, text);
            }
            if (!g_attachments)
                Log(false, "spell visuals: attaches as retail names them (RetailSpellAttachments off)");
            else
            {
                std::snprintf(text, sizeof text, "spell visuals: model attaches (RetailSpellAttachments): %u origin attaches "
                              "a positioner places on an attachment of the unit put on it (Positioner %s), %u on the "
                              "virtual attachment 56 put on 38; %u positioners still not carried",
                              l.positionedAttaches, t.HasPositioners() ? "read" : "absent", l.virtualAttaches,
                              l.positioners);
                Log(false, text);
            }
            if (!g_moments)
                Log(false, "spell visuals: one kit a moment, as retail names them (RetailSpellMoments off)");
            else
            {
                std::snprintf(text, sizeof text, "spell visuals: moments (RetailSpellMoments): %u kits of a filled moment "
                              "joined to its kit, %u visuals without a channel kit channelling their precast kit, %u "
                              "persistent area kits drawing their first model", l.mergedKits, l.channelsFromPrecast,
                              l.areaModels);
                Log(false, text);
            }
            if (!g_missiles)
                Log(false, "spell visuals: projectiles off (RetailSpellMissiles): no retail visual has a projectile");
            else if (!t.HasMissiles())
            {
                std::snprintf(text, sizeof text, "spell visuals: no SpellVisualMissile table (%s): no retail visual has a "
                              "projectile", t.MissileError().c_str());
                Log(false, text);
            }
            else
            {
                std::snprintf(text, sizeof text, "spell visuals: %u visuals with a projectile (SpellVisualMissile); not "
                              "carried: %u missile sets without rows, %u projectiles after a set's first, %u positioners, "
                              "%u motions the client's SpellMissileMotion lacks, %u projectiles drawing no model, %u "
                              "projectile flags; %u with raw attachment ids (flag 0x200)",
                              g_built.missiles, l.missiles, l.extraMissiles, l.missilePositioners, l.missileMotions,
                              l.modellessMissiles, l.missileFlags, l.rawAttachments);
                Log(false, text);
            }
        }

        /// A copy of the built rows of a table in the client's allocator (JoinRows takes it over).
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

        /// A client model attach row of a retail kit: the retail kit names its own.
        bool OfRetailKit(const uint8_t* record, void*)
        {
            const auto* r = reinterpret_cast<const SpellVisualKitModelAttachRec*>(record);
            return g_kitSet.count(r->m_parentSpellVisualKitID) != 0;
        }
    }

    void SetRetailSpellVisuals(bool on) { g_on = on; }

    void SetRetailSpellMissiles(bool on) { g_missiles = on; }

    void SetRetailSpellAnimations(bool on) { g_anims = on; }

    void SetRetailSpellAttachments(bool on) { g_attachments = on; }

    void SetRetailSpellMoments(bool on) { g_moments = on; }

    void SetRetailLoneKits(bool on) { g_loneKits = on; }

    void ResetSpellVisuals()
    {
        g_read = g_have = false;
        g_joined = 0;
        g_built = spellvisual::Built{};
        g_kitIds.clear();
        g_kitSet.clear();
        for (Report& r : g_reports)
            r = Report{};
    }

    void JoinSpellVisualTable(SpellVisualTable table, void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        Read();
        if (!g_have)
            return;
        const ClientTable view = View(db);
        const TableBinding& binding = kBindings[Index(table)];
        Report& report = g_reports[Index(table)];
        uint8_t* rows = nullptr;
        uint32_t count = 0;
        DropStockFn drop = nullptr;
        switch (table)
        {
            case SpellVisualTable::SpellVisual:
                rows = Copy(g_built.visuals, file, line), count = uint32_t(g_built.visuals.size());
                break;
            case SpellVisualTable::SpellVisualKit:
                rows = Copy(g_built.kits, file, line), count = uint32_t(g_built.kits.size());
                break;
            case SpellVisualTable::SpellVisualKitModelAttach:
                rows = Copy(g_built.attaches, file, line), count = uint32_t(g_built.attaches.size());
                drop = &OfRetailKit;
                break;
            case SpellVisualTable::SpellVisualEffectName:
            {
                // An id the client holds keeps the client's name: the client finds some rows by it
                // (SpellVisualEffectNameDB_CacheNamedIds 0x006F7520, "HARDCODED Mount Poof" 1185...).
                std::vector<SpellVisualEffectNameRec> names = g_built.names;
                auto* d = static_cast<WowClientDB_SpellVisual<SpellVisualEffectNameRec>*>(db);
                for (SpellVisualEffectNameRec& n : names)
                    if (d->m_loaded && d->m_recordsById && n.m_id >= d->m_minID && n.m_id <= d->m_maxID)
                        if (const SpellVisualEffectNameRec* own = d->m_recordsById[n.m_id - d->m_minID]; own && own->m_name)
                            n.m_name = own->m_name;
                rows = Copy(names, file, line), count = uint32_t(names.size());
                break;
            }
            default:
                return;
        }
        if (count && !rows)
        {
            Log(true, "spell visuals: no memory for the retail rows: the client's own table stays");
            return;
        }
        JoinRows(binding, view, stringBytes, rows, count, file, line, report, drop);
        ++g_joined;
    }

    const Report& SpellVisualTableReport(SpellVisualTable table) { return g_reports[Index(table)]; }

    const char* SpellVisualTableName(SpellVisualTable table) { return kBindings[Index(table)].table; }

    RetailKits JoinedRetailKits()
    {
        RetailKits k;
        k.ids = g_kitIds.data();
        k.count = static_cast<uint32_t>(g_kitIds.size());
        k.attaches = static_cast<uint32_t>(g_built.attaches.size());
        std::unordered_set<int32_t> with;
        for (const SpellVisualKitModelAttachRec& a : g_built.attaches)
            with.insert(a.m_parentSpellVisualKitID);
        k.withAttaches = static_cast<uint32_t>(with.size());
        return k;
    }

    void SetSpellVisualLog(LogFn log)
    {
        g_log = log;
        SetJoinLog(log);
    }
}
