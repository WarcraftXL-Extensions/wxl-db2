// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual tables and the client's rows they make.
//
// Retail splits a visual over seven tables: SpellVisual (the visual), SpellVisualEvent (when each kit plays, on whom:
// relationship SpellVisualID), SpellVisualKit, SpellVisualKitEffect (what a kit does: relationship
// ParentSpellVisualKitID, EffectType + Effect), SpellVisualKitModelAttach (a model on an attachment),
// SpellVisualEffectName (the model's FileDataID) and SpellVisualAnim (an animation). The client 3.3.5 holds a visual as
// one SpellVisual row naming one kit per moment, a kit as one SpellVisualKit row (one sound, one animation, effect
// slots) and its SpellVisualKitModelAttach rows, and the models as SpellVisualEffectName rows by path. Build turns the
// first into the second, from the visuals the files hold, through what they reach: see the README's table.

#pragma once

#include "table/Db2Table.hpp"
#include "tables/SpellVisualRecords.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2::spellvisual
{
    /// The seven retail tables (12.1.7 layouts; any layout hash of the same fields: an export rewrites them).
    class RetailTables
    {
    public:
        enum Index : uint8_t
        {
            Visual,
            Event,
            Kit,
            KitEffect,
            ModelAttach,
            EffectName,
            Anim,
            Count,
        };

        /// From the client's files (DBFilesClient\SpellVisual.db2 ...). False, with `error`, when one is absent or does
        /// not decode: then none is used.
        bool Load(std::string* error);
        /// From bytes in memory (tests), in Index order.
        bool LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error);

        const Table& operator[](Index i) const { return m_tables[i]; }
        static const char* FileName(Index i);

    private:
        Table m_tables[Count];
    };

    /// What the translation could not carry, counted (the README lists each).
    struct Lost
    {
        uint32_t extraKits = 0;        // events whose slot another event already filled (3.3.5: one kit a moment)
        uint32_t unknownEvents = 0;    // events of a moment / target the client has no slot for
        uint32_t missiles = 0;         // visuals with a missile set (SpellVisualMissile: not carried, no missile)
        uint32_t flags = 0;            // visuals with retail flags (other meanings: 0)
        uint32_t extraSounds = 0;      // a kit's sounds after its first
        uint32_t extraAnims = 0;       // a kit's animations after its first
        uint32_t animKits = 0;         // animations by AnimKit or past the client's AnimationData
        uint32_t procedures = 0;       // procedural effects (SpellProceduralEffect: other indexes)
        uint32_t cameras = 0;          // camera effects (CameraEffect: no proven CameraShakes match)
        uint32_t otherEffects = 0;     // effect types 4 and 7..20
        uint32_t scaledAttaches = 0;   // model attaches of a scale other than 1 (the client has no field)
        uint32_t positioners = 0;      // model attaches placed by a positioner
        uint32_t delayedAttaches = 0;  // model attaches with a start delay
        uint32_t sharedAttaches = 0;   // model attaches another kit already names (3.3.5: one parent)
        uint32_t originAttaches = 0;   // retail origin (-1) attaches of a state or channel kit made Base (19): carried, counted
        uint32_t missingRows = 0;      // ids an event, effect or attach names that its table lacks
        uint32_t modellessNames = 0;   // effect names without a model (a texture alone)
        uint32_t unnamedModels = 0;    // models no name table names when the tables load (the fallback path)
    };

    /// The client's rows made from the retail tables, by table, ids as Blizzard numbers them.
    struct Built
    {
        std::vector<gen::SpellVisualRec> visuals;
        std::vector<gen::SpellVisualKitRec> kits;
        std::vector<gen::SpellVisualKitModelAttachRec> attaches;
        std::vector<gen::SpellVisualEffectNameRec> names;
        /// The texts the names point at (path and name of each, in `names` order).
        std::vector<std::string> paths, labels;
        Lost lost;
    };

    /// The largest animation id the client's AnimationData holds (3.3.5 AnimationData.dbc: 506 rows, ids 0..505).
    constexpr int32_t kClientAnimMax = 505;

    /// The client's slot of a retail event (StartEvent, TargetType), proven on the visuals both clients hold (README):
    /// the offset of the kit field in SpellVisualRec, or -1 when the client has none.
    int32_t SlotOf(uint32_t startEvent, uint32_t targetType);

    /// A FileDataID's model path, or false (`out` then holds the fallback "fdid\<id>.m2").
    using ModelNameFn = bool (*)(uint32_t fileDataId, char* out, uint32_t size);

    /// The rows the visuals of `t` reach (every SpellVisual row the file holds; a kit, attach or name no visual reaches
    /// is not made). The texts of `out.names` point into `out.paths` / `out.labels` (valid while `out` lives).
    void Build(const RetailTables& t, ModelNameFn name, Built& out);
}
