// SPDX-License-Identifier: GPL-3.0-or-later
// What Build keeps while it turns the retail tables into the client's rows, shared by the parts that make each kind.

#pragma once

#include "SpellVisuals.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace wxl_db2::spellvisual
{
    // M2 attachments (wowdev M2 Attachments): 56 VirtualSpellDirected (Battle for Azeroth on) is computed by the
    // retail engine, no model holds it (the 24 player skeletons deployed hold 0..22, 26..38, 47..49, 53..55, 57,
    // 73, 74); 38 SpellHandDirected is the real point of the same name. A missing attachment puts the effect on
    // the unit's origin: CM2Model::AttachToParent 0x00831630 keeps index 0xFFFF for an id past the lookup or
    // unmapped, which CM2Model::AnimateAttachmentsMT 0x0082E550 draws with the parent's base matrix.
    inline constexpr int32_t kAttachVirtualSpellDirected = 56, kAttachSpellHandDirected = 38;

    // The longest AnimationData fallback chain followed (retail: at most 6 steps down to an id the client has).
    inline constexpr int kMaxFallbackSteps = 16;

    // SpellVisualEffectName.Type 3..7 (no model): the weapon a projectile shows, the client's m_missileModel
    // -1..-5 (CGUnit_C::CreateMissile 0x00733820: -1/-2/-3 the unit's items, -4/-5 the ammo). Measured on the 78
    // visuals both clients hold with a weapon projectile: -1 is Type 3 (40 of 41), -2 Type 4 (9 of 9), -3 Type 5
    // (7 of 7), -4 Type 6 (9 of 12), -5 Type 7 (7 of 9); the others name a model of their own.
    inline constexpr uint32_t kWeaponTypeFirst = 3, kWeaponTypeLast = 7;

    // SpellVisualKitEffect.EffectType (wowdev DB/SpellVisualKitEffect).
    inline constexpr uint32_t kProcedural = 1, kModelAttach = 2, kCameraEffect = 3, kSound = 5, kAnim = 6;

    // M2 attachment 19 Base (wowdev M2 attachments): the model's origin.
    inline constexpr int32_t kAttachBase = 19;

    inline float AsFloat(uint32_t v) { return std::bit_cast<float>(v); }
    inline int32_t Int8(uint32_t v) { return static_cast<int8_t>(v & 0xFF); }
    inline int32_t Int16(uint32_t v) { return static_cast<int16_t>(v & 0xFFFF); }

    /// A table's rows by their relationship key, each list by row id.
    using RowsByParent = std::unordered_map<uint32_t, std::vector<const wdc5::Row*>>;

    /// One run of Build: the tables read, the rows made so far, and the ids the parts ask of each other.
    struct Builder
    {
        Builder(const RetailTables& tables, ModelNameFn nameFn, Built& built, const Options& opts);

        const RetailTables& t;
        ModelNameFn name;
        Built& out;
        const Options& options;
        Lost& lost;
        const Table& visuals;
        const Table& kitTable;
        const Table& attachTable;
        const Table& nameTable;
        const Table& animTable;
        const Table& missileTable;
        const RowsByParent events;
        const RowsByParent effects;
        const bool missiles;
        // The kit animations: an AnimKit's first segment, a retail id past the client's through its fallbacks.
        const Table& segmentTable;
        const Table& animDataTable;
        const bool bySegment;
        const bool byFallback;
        const RowsByParent segmentsOf;
        const RowsByParent missileSets;
        std::vector<uint32_t> nameOrder;
        std::unordered_set<uint32_t> nameSeen;
        std::vector<uint32_t> kitOrder;
        std::unordered_set<uint32_t> kitSeen, lasting, placed, persistent;
        // The kits of a filled moment whose effects join the moment's kit (options.moments).
        std::unordered_map<uint32_t, std::vector<uint32_t>> mergedInto;
        // The retail Scale of each made attach, in out.attaches order (Build sorts the attaches after Names).
        std::vector<float> attachScales;
        // The effect names a projectile names by id: nothing scales them, they stay at the name's own scale.
        std::unordered_set<uint32_t> bareNames;
        // The area kits whose first attach gives their world effect: the kit's and the attach's index in out.
        std::vector<std::pair<size_t, size_t>> worldEffects;

        void WantName(uint32_t n)
        {
            if (n && nameSeen.insert(n).second)
                nameOrder.push_back(n);
        }

        void WantKit(uint32_t kit)
        {
            if (kit && kitSeen.insert(kit).second)
                kitOrder.push_back(kit);
        }

        /// A retail animation id as one the client plays; `lostOne` when none, `fellBack` when a fallback.
        int32_t Playable(int32_t anim, bool& lostOne, bool& fellBack) const;
        /// The first segment of an animation kit, its AnimID; -1 when none.
        int32_t FirstSegmentAnim(uint32_t animKit) const;
        /// A visual's projectile: the first row of its missile set.
        void Missile(const wdc5::Row& r, client::SpellVisualRec& v);
        /// The projectile's attachments of a visual.
        void Attachments(const wdc5::Row& r, client::SpellVisualRec& v) const;

        /// The visuals, by id: the kit of each moment, the first event of a slot filling it.
        void Visuals();
        /// The kits of the file no visual reaches, made as kits that last on a unit.
        void LoneKits();
        /// The kits the visuals name: one sound, one animation, their model attaches.
        void Kits();
        /// The effect names the attaches name.
        void Names();
        /// The attaches' scales, carried by the effect names they point to: folded into a name every attach naming it
        /// agrees on, else one copy of the name, with a new id, per scale. Called by Names, once its rows are made.
        void ScaleNames();
    };
}
