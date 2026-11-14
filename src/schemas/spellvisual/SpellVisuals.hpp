// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual tables and the client's rows they make.
//
// Retail splits a visual over eight tables: SpellVisual (the visual), SpellVisualEvent (when each kit plays, on whom:
// relationship SpellVisualID), SpellVisualKit, SpellVisualKitEffect (what a kit does: relationship
// ParentSpellVisualKitID, EffectType + Effect), SpellVisualKitModelAttach (a model on an attachment),
// SpellVisualEffectName (the model's FileDataID), SpellVisualAnim (an animation) and SpellVisualMissile (the visual's
// projectiles: relationship SpellVisualMissileSetID). The client 3.3.5 holds a visual as one SpellVisual row naming one
// kit per moment and one projectile, a kit as one SpellVisualKit row (one sound, one animation, effect slots) and its
// SpellVisualKitModelAttach rows, and the models as SpellVisualEffectName rows by path. Build turns the first into the
// second, from the visuals the files hold, through what they reach: see the README's table.

#pragma once

#include "table/Db2Table.hpp"
#include "tables/SpellVisualRecords.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2::spellvisual
{
    /// The eight retail tables (12.1.7 layouts; any layout hash of the same fields: an export rewrites them).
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
            Missile, // optional: without it no visual has a projectile (MissileError says why)
            Count,
        };

        /// From the client's files (DBFilesClient\SpellVisual.db2 ...). False, with `error`, when one of the seven
        /// first is absent or does not decode: then none is used. SpellVisualMissile absent or not decoding leaves the
        /// visuals without projectiles (HasMissiles false, MissileError why).
        bool Load(std::string* error);
        /// From bytes in memory (tests), in Index order; an empty Missile entry: no missile table.
        bool LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error);

        const Table& operator[](Index i) const { return m_tables[i]; }
        static const char* FileName(Index i);
        bool HasMissiles() const { return m_missiles; }
        const std::string& MissileError() const { return m_missileError; }

    private:
        Table m_tables[Count];
        bool m_missiles = false;
        std::string m_missileError;
    };

    /// What the translation could not carry, counted (the README lists each).
    struct Lost
    {
        uint32_t extraKits = 0;        // events whose slot another event already filled (3.3.5: one kit a moment)
        uint32_t unknownEvents = 0;    // events of a moment / target the client has no slot for
        uint32_t missiles = 0;         // visuals whose missile set is not carried (no SpellVisualMissile table, missiles
                                       // off, or a set without rows)
        uint32_t flags = 0;            // visuals with retail flags the client does not read (past kClientVisualFlags),
                                       // or with any flag when missiles are off
        uint32_t extraMissiles = 0;    // a missile set's rows after its first (3.3.5: one projectile a visual)
        uint32_t missilePositioners = 0; // projectiles placed by a cast or impact positioner (visual or missile row)
        uint32_t missileMotions = 0;   // projectile motions the client's SpellMissileMotion lacks (none then)
        uint32_t modellessMissiles = 0; // projectiles whose effect name draws neither a model nor a weapon (none then)
        uint32_t missileFlags = 0;     // projectiles with flags past the follow-ground bits (kClientMissileFlags)
        uint32_t rawAttachments = 0;   // projectiles whose attachments the client's index table cannot name: carried
                                       // as raw attachment ids (visual flag 0x200), counted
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
        uint32_t missingRows = 0;      // ids an event, effect, attach or missile names that its table lacks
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
        uint32_t missiles = 0; // visuals made with a projectile
        Lost lost;
    };

    /// The attachment ids the client names its projectile attachments by: SpellVisual m_missileAttachment and
    /// m_missileDestinationAttachment are an index into this table unless the visual's flag 0x200 makes them raw
    /// attachment ids (Wow.exe s_effectAttachmentIds 0x00ADAA20, read by CGUnit_C::HasAttachmentForEffect 0x0071A7F0
    /// and CGUnit_C::SetPrecastMissileModel 0x00722950, `and edi, 0x200` at 0x007229B8). Index 13 is the ranged
    /// weapon's (retail -2).
    constexpr int32_t kEffectAttachmentIds[16] = { 20, 34, 19, 21, 22, 17, 23, 24, 25, 15, 16, 37, 38, 22, 47, 48 };
    /// The visual flags the client reads (0x1, 0x4, 0x8, 0x10, 0x20, 0x40, 0x100), the same meaning in both clients:
    /// 9 296 of the 9 392 visuals both hold have the same flags (README).
    constexpr uint32_t kClientVisualFlags = 0x17D;
    /// The visual flag that makes the projectile attachments raw attachment ids (set by Build alone).
    constexpr uint32_t kRawAttachments = 0x200;
    /// The projectile flags the client keeps as its follow-ground flags (CMissile m_motionFlags: 0x1, 0x4, 0x8 read;
    /// 0x2 unread).
    constexpr uint32_t kClientMissileFlags = 0xF;

    /// The client's projectile attachment for a retail attachment id: -1 kept (none), -2 the ranged weapon (13), else
    /// the first index of kEffectAttachmentIds naming it; kNoIndex when none does.
    constexpr int32_t kNoIndex = -100;
    int32_t MissileAttachmentIndex(int32_t retail);

    /// The largest animation id the client's AnimationData holds (3.3.5 AnimationData.dbc: 506 rows, ids 0..505).
    constexpr int32_t kClientAnimMax = 505;

    /// The client's slot of a retail event (StartEvent, TargetType), proven on the visuals both clients hold (README):
    /// the offset of the kit field in SpellVisualRec, or -1 when the client has none.
    int32_t SlotOf(uint32_t startEvent, uint32_t targetType);

    /// A FileDataID's model path, or false (`out` then holds the fallback "fdid\<id>.m2").
    using ModelNameFn = bool (*)(uint32_t fileDataId, char* out, uint32_t size);

    /// Whether the client's SpellMissileMotion holds a motion id: a motion it lacks is not carried (the client would
    /// fly the projectile by a script it does not have).
    using MotionKnownFn = bool (*)(uint32_t motionId);

    struct Options
    {
        /// The projectiles (SpellVisualMissile) and the visual flags the client reads (Db2Settings::RetailSpellMissiles).
        bool missiles = true;
        /// Null: every motion carried.
        MotionKnownFn motionKnown = nullptr;
    };

    /// The rows the visuals of `t` reach (every SpellVisual row the file holds; a kit, attach or name no visual reaches
    /// is not made). The texts of `out.names` point into `out.paths` / `out.labels` (valid while `out` lives).
    void Build(const RetailTables& t, ModelNameFn name, Built& out, const Options& options = {});
}
