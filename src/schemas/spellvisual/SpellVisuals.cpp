// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual tables: declarations, and the client's rows they make.

#include "SpellVisuals.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace wxl_db2::spellvisual
{
    namespace
    {
        // The 12.1.7 layouts (WoWDBDefs): the id in the id list, the relationship in the file's relationship block.
        // SpellVisual 4B85C90F.
        constexpr Field kVisualFields[] = {
            { "MissileCastOffset", 3 }, { "MissileImpactOffset", 3 }, { "StateKit" }, { "AnimEventSoundID" }, { "Flags" },
            { "MissileAttachment" }, { "MissileDestinationAttachment" }, { "MissileCastPositionerID" },
            { "MissileImpactPositionerID" }, { "MissileTargetingKit" }, { "HostileSpellVisualID" },
            { "CasterSpellVisualID" }, { "SpellVisualMissileSetID" }, { "DamageNumberDelay" },
            { "LowViolenceSpellVisualID" }, { "RaidSpellVisualMissileSetID" },
            { "ReducedUnexpectedCameraMovementSpellVisualID" },
        };
        // SpellVisualEvent 865F512E (relationship: SpellVisualID).
        constexpr Field kEventFields[] = {
            { "StartEvent" }, { "EndEvent" }, { "StartMinOffsetMs" }, { "StartMaxOffsetMs" }, { "EndMinOffsetMs" },
            { "EndMaxOffsetMs" }, { "TargetType" }, { "SpellVisualKitID" }, { "StartEmpowerStage" }, { "EndEmpowerStage" },
        };
        // SpellVisualKit C069D9C4.
        constexpr Field kKitFields[] = {
            { "ClutterLevel" }, { "FallbackSpellVisualKitID" }, { "DelayMin" }, { "DelayMax" },
            { "MinimumSpellVisualDensityFilterType" }, { "MinimumSpellVisualDensityFilterParam" },
            { "ReducedSpellVisualDensityFilterType" }, { "ReducedSpellVisualDensityFilterParam" }, { "Flags", 2 },
        };
        // SpellVisualKitEffect E3206CA2 (relationship: ParentSpellVisualKitID).
        constexpr Field kKitEffectFields[] = { { "EffectType" }, { "Effect" } };
        // SpellVisualKitModelAttach 02CF8554 (relationship: ParentSpellVisualKitID).
        constexpr Field kModelAttachFields[] = {
            { "Offset", 3 }, { "OffsetVariation", 3 }, { "SpellVisualEffectNameID" }, { "AttachmentID" }, { "PositionerID" },
            { "Yaw" }, { "Pitch" }, { "Roll" }, { "YawVariation" }, { "PitchVariation" }, { "RollVariation" }, { "Scale" },
            { "ScaleVariation" }, { "StartAnimID" }, { "AnimID" }, { "EndAnimID" }, { "AnimKitID" }, { "Flags" },
            { "LowDefModelAttachID" }, { "StartDelay" }, { "Field_9_0_1_33978_021" }, { "Field_11_0_0_54210_022" },
        };
        // SpellVisualEffectName 2245CEE6.
        constexpr Field kEffectNameFields[] = {
            { "ModelFileDataID" }, { "BaseMissileSpeed" }, { "Scale" }, { "MinAllowedScale" }, { "MaxAllowedScale" },
            { "Alpha" }, { "Flags" }, { "TextureFileDataID" }, { "EffectRadius" }, { "Type" }, { "GenericID" },
            { "RibbonQualityID" }, { "DissolveEffectID" }, { "ModelPosition" }, { "Field_9_1_0_38549_014" },
            { "Field_11_0_0_54210_015" },
        };
        // SpellVisualAnim F233613A.
        constexpr Field kAnimFields[] = { { "InitialAnimID" }, { "LoopAnimID" }, { "AnimKitID" }, { "Field_12_0_0_63967_003" } };

        // SpellVisualMissile EC765EB2 (the id inline; relationship: SpellVisualMissileSetID).
        constexpr Field kMissileFields[] = {
            { "CastOffset", 3 }, { "ImpactOffset", 3 }, { "ID" }, { "SpellVisualEffectNameID" }, { "SoundEntriesID" },
            { "Attachment" }, { "DestinationAttachment" }, { "CastPositionerID" }, { "ImpactPositionerID" },
            { "FollowGroundHeight" }, { "FollowGroundDropSpeed" }, { "FollowGroundApproach" }, { "Flags" },
            { "SpellMissileMotionID" }, { "AnimKitID" }, { "ClutterLevel" }, { "DecayTimeAfterImpact" },
            { "Field_11_0_0_54210_017" }, { "MinimumSpellVisualDensityFilterType" },
            { "MinimumSpellVisualDensityFilterParam" }, { "ReducedSpellVisualDensityFilterType" },
            { "ReducedSpellVisualDensityFilterParam" },
        };

        constexpr Definition kDefinitions[RetailTables::Count] = {
            { "spellvisual", "spellvisual.db2", 0, kVisualFields },
            { "spellvisualevent", "spellvisualevent.db2", 0, kEventFields },
            { "spellvisualkit", "spellvisualkit.db2", 0, kKitFields },
            { "spellvisualkiteffect", "spellvisualkiteffect.db2", 0, kKitEffectFields },
            { "spellvisualkitmodelattach", "spellvisualkitmodelattach.db2", 0, kModelAttachFields },
            { "spellvisualeffectname", "spellvisualeffectname.db2", 0, kEffectNameFields },
            { "spellvisualanim", "spellvisualanim.db2", 0, kAnimFields },
            { "spellvisualmissile", "spellvisualmissile.db2", 0, kMissileFields },
        };

        // SpellVisualEffectName.Type 3..7 (no model): the weapon a projectile shows, the client's m_missileModel
        // -1..-5 (CGUnit_C::CreateMissile 0x00733820: -1/-2/-3 the unit's items, -4/-5 the ammo). Measured on the 78
        // visuals both clients hold with a weapon projectile: -1 is Type 3 (40 of 41), -2 Type 4 (9 of 9), -3 Type 5
        // (7 of 7), -4 Type 6 (9 of 12), -5 Type 7 (7 of 9); the others name a model of their own.
        constexpr uint32_t kWeaponTypeFirst = 3, kWeaponTypeLast = 7;

        // SpellVisualKitEffect.EffectType (wowdev DB/SpellVisualKitEffect).
        constexpr uint32_t kProcedural = 1, kModelAttach = 2, kCameraEffect = 3, kSound = 5, kAnim = 6;

        // M2 attachment 19 Base (wowdev M2 attachments): the model's origin.
        constexpr int32_t kAttachBase = 19;

        float AsFloat(uint32_t v) { return std::bit_cast<float>(v); }
        int32_t Int8(uint32_t v) { return static_cast<int8_t>(v & 0xFF); }
        int32_t Int16(uint32_t v) { return static_cast<int16_t>(v & 0xFFFF); }

        /// A client animation id from a retail one (int16, -1 none): kept when the client's AnimationData has it.
        int32_t ClientAnim(int32_t anim, bool& lost)
        {
            if (anim < 0)
                return -1;
            if (anim > kClientAnimMax)
            {
                lost = true;
                return -1;
            }
            return anim;
        }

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

        void Fill(int32_t* p, size_t n, int32_t v) { std::fill(p, p + n, v); }
    }

    const char* RetailTables::FileName(Index i) { return kDefinitions[i].filename.data(); }

    bool RetailTables::Load(std::string* error)
    {
        for (int i = 0; i < Missile; ++i)
            if (!m_tables[i].Load(kDefinitions[i], error))
            {
                for (Table& t : m_tables)
                    t = Table{};
                return false;
            }
        // The projectiles' table is optional: an export before it held none.
        m_missiles = m_tables[Missile].Load(kDefinitions[Missile], &m_missileError);
        if (!m_missiles)
            m_tables[Missile] = Table{};
        return true;
    }

    bool RetailTables::LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error)
    {
        for (int i = 0; i < Missile; ++i)
            if (!m_tables[i].LoadBytes(kDefinitions[i], files[i].data(), files[i].size(), error))
                return false;
        m_missiles = false;
        m_missileError = "no file";
        if (!files[Missile].empty())
            m_missiles = m_tables[Missile].LoadBytes(kDefinitions[Missile], files[Missile].data(), files[Missile].size(),
                                                     &m_missileError);
        if (!m_missiles)
            m_tables[Missile] = Table{};
        return true;
    }

    int32_t MissileAttachmentIndex(int32_t retail)
    {
        if (retail == -1)
            return -1;
        if (retail == -2)
            return 13;
        for (int32_t i = 0; i < 16; ++i)
            if (i != 13 && kEffectAttachmentIds[i] == retail)
                return i;
        return kNoIndex;
    }

    int32_t SlotOf(uint32_t startEvent, uint32_t targetType)
    {
        using V = gen::SpellVisualRec;
        switch (startEvent)
        {
            case 1: return offsetof(V, m_precastKit);
            case 3: return offsetof(V, m_castKit);
            case 4: return offsetof(V, m_missileTargetingKit);
            case 5: return offsetof(V, m_impactAreaKit);
            case 6:
                if (targetType == 1 || targetType == 2)
                    return offsetof(V, m_impactKit);
                if (targetType == 3)
                    return offsetof(V, m_instantAreaKit);
                if (targetType == 4)
                    return offsetof(V, m_targetImpactKit);
                return -1;
            case 7: return offsetof(V, m_stateKit);
            case 8: return offsetof(V, m_stateDoneKit);
            case 9: return offsetof(V, m_persistentAreaKit);
            case 11: return offsetof(V, m_channelKit);
            default: return -1;
        }
    }

    void Build(const RetailTables& t, ModelNameFn name, Built& out, const Options& options)
    {
        out = Built{};
        Lost& lost = out.lost;
        const Table& visuals = t[RetailTables::Visual];
        const Table& kitTable = t[RetailTables::Kit];
        const Table& attachTable = t[RetailTables::ModelAttach];
        const Table& nameTable = t[RetailTables::EffectName];
        const Table& animTable = t[RetailTables::Anim];
        const Table& missileTable = t[RetailTables::Missile];
        const auto events = ByParent(t[RetailTables::Event]);
        const auto effects = ByParent(t[RetailTables::KitEffect]);
        const bool missiles = options.missiles && t.HasMissiles();
        const std::unordered_map<uint32_t, std::vector<const wdc5::Row*>> missileSets =
            missiles ? ByParent(missileTable) : std::unordered_map<uint32_t, std::vector<const wdc5::Row*>>{};
        std::vector<uint32_t> nameOrder;
        std::unordered_set<uint32_t> nameSeen;
        const auto wantName = [&](uint32_t n) {
            if (n && nameSeen.insert(n).second)
                nameOrder.push_back(n);
        };

        // A visual's projectile: the first row (by id) of its missile set. Proven field by field on the 1 797 visuals
        // both clients hold with a projectile (README, test wxl-db2-spell-missile-retail).
        const auto missile = [&](const wdc5::Row& r, gen::SpellVisualRec& v) {
            const uint32_t setId = visuals.Value(r, "SpellVisualMissileSetID");
            if (!setId)
                return;
            const auto it = missileSets.find(setId);
            if (it == missileSets.end())
            {
                ++lost.missiles;
                return;
            }
            const wdc5::Row& m = *it->second.front();
            lost.extraMissiles += static_cast<uint32_t>(it->second.size() - 1);
            // The model: the effect name (its id 1:1, its row made below), a weapon (Type 3..7: -1..-5), or none (id
            // 0: the client then shows the cast's ammo, as its own rows do). A name that draws nothing would show the
            // client's error cube (CreateMissile): no projectile then.
            int32_t model = 0;
            if (const uint32_t effect = missileTable.Value(m, "SpellVisualEffectNameID"))
            {
                const wdc5::Row* n = nameTable.Find(effect);
                const uint32_t type = n ? nameTable.Value(*n, "Type") : 0;
                if (!n)
                {
                    ++lost.missingRows;
                    return;
                }
                if (type >= kWeaponTypeFirst && type <= kWeaponTypeLast)
                    model = -static_cast<int32_t>(type - kWeaponTypeFirst + 1);
                else if (nameTable.Value(*n, "ModelFileDataID"))
                    model = static_cast<int32_t>(effect), wantName(effect);
                else
                {
                    ++lost.modellessMissiles;
                    return;
                }
            }
            v.m_hasMissile = 1;
            v.m_missileModel = model;
            // SoundEntriesID is a SoundKit id (3 011 for the client's visual 67 in both): SE2 plays it by
            // GetSoundKitDef, which serves retail kits.
            v.m_missileSound = static_cast<int32_t>(missileTable.Value(m, "SoundEntriesID"));
            v.m_missileFollowGroundHeight = static_cast<int32_t>(missileTable.Value(m, "FollowGroundHeight"));
            v.m_missileFollowGroundDropSpeed = static_cast<int32_t>(missileTable.Value(m, "FollowGroundDropSpeed"));
            v.m_missileFollowGroundApproach = static_cast<int32_t>(missileTable.Value(m, "FollowGroundApproach"));
            const uint32_t flags = missileTable.Value(m, "Flags");
            v.m_missileFollowGroundFlags = static_cast<int32_t>(flags & kClientMissileFlags);
            // Retail sets 0x200 on every projectile (DEVINÉ: a retail meaning; the client has no such bit).
            lost.missileFlags += (flags & ~(kClientMissileFlags | 0x200u)) != 0;
            if (const uint32_t motion = missileTable.Value(m, "SpellMissileMotionID"))
            {
                if (!options.motionKnown || options.motionKnown(motion))
                    v.m_missileMotion = static_cast<int32_t>(motion);
                else
                    ++lost.missileMotions;
            }
            lost.missilePositioners += visuals.Value(r, "MissileCastPositionerID") || visuals.Value(r, "MissileImpactPositionerID") ||
                                       missileTable.Value(m, "CastPositionerID") || missileTable.Value(m, "ImpactPositionerID");
            lost.rawAttachments += (v.m_flags & kRawAttachments) != 0;
            ++out.missiles;
        };

        // The projectile's attachments: the visual's own (the client's rows match them, not the missile row's), as an
        // index of the client's table, or raw ids under the visual flag 0x200 when the table cannot name one. The
        // client reads them for a projectile and for the precast model of flag 0x20 (SetPrecastMissileModel), and
        // indexes its table with the destination unchecked (CGUnit_C::CreateMissile 0x00733820): never -1 there.
        const auto attachments = [&](const wdc5::Row& r, gen::SpellVisualRec& v) {
            const int32_t from = Int8(visuals.Value(r, "MissileAttachment"));
            const int32_t to = Int8(visuals.Value(r, "MissileDestinationAttachment"));
            const int32_t fromIndex = MissileAttachmentIndex(from), toIndex = MissileAttachmentIndex(to);
            if (fromIndex != kNoIndex && toIndex != kNoIndex && toIndex != -1)
                v.m_missileAttachment = fromIndex, v.m_missileDestinationAttachment = toIndex;
            else
            {
                v.m_missileAttachment = from;
                v.m_missileDestinationAttachment = to;
                v.m_flags |= static_cast<int32_t>(kRawAttachments);
            }
        };

        // The visuals, by id: the kit of each moment, the first event of a slot filling it.
        std::vector<const wdc5::Row*> visualRows;
        for (const wdc5::Row& r : visuals.Rows())
            visualRows.push_back(&r);
        std::sort(visualRows.begin(), visualRows.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
        std::vector<uint32_t> kitOrder;
        std::unordered_set<uint32_t> kitSeen, lasting, placed;
        const auto wantKit = [&](uint32_t kit) {
            if (kit && kitSeen.insert(kit).second)
                kitOrder.push_back(kit);
        };
        const Table& eventTable = t[RetailTables::Event];
        for (const wdc5::Row* r : visualRows)
        {
            gen::SpellVisualRec v{};
            v.m_id = static_cast<int32_t>(r->id);
            v.m_animEventSoundID = static_cast<int32_t>(visuals.Value(*r, "AnimEventSoundID"));
            for (int e = 0; e < 3; ++e)
            {
                v.m_missileCastOffset[e] = AsFloat(visuals.Value(*r, "MissileCastOffset", e));
                v.m_missileImpactOffset[e] = AsFloat(visuals.Value(*r, "MissileImpactOffset", e));
            }
            const uint32_t visualFlags = visuals.Value(*r, "Flags");
            if (options.missiles)
            {
                // The flags the client reads keep their meaning (9 296 of the 9 392 visuals both hold: the same).
                v.m_flags = static_cast<int32_t>(visualFlags & kClientVisualFlags);
                lost.flags += (visualFlags & ~kClientVisualFlags) != 0;
                attachments(*r, v);
                if (t.HasMissiles())
                    missile(*r, v);
                else
                    lost.missiles += visuals.Value(*r, "SpellVisualMissileSetID") != 0;
            }
            else
            {
                // Before the projectiles (Db2Settings::RetailSpellMissiles off): no flag, no projectile.
                v.m_missileAttachment = Int8(visuals.Value(*r, "MissileAttachment"));
                v.m_missileDestinationAttachment = 1;
                lost.missiles += visuals.Value(*r, "SpellVisualMissileSetID") != 0;
                lost.flags += visualFlags != 0;
            }
            uint8_t* rec = reinterpret_cast<uint8_t*>(&v);
            const auto set = [&](int32_t slot, uint32_t kit) {
                int32_t& field = *reinterpret_cast<int32_t*>(rec + slot);
                if (field)
                    ++lost.extraKits;
                else
                    field = static_cast<int32_t>(kit);
            };
            if (const uint32_t state = visuals.Value(*r, "StateKit"))
                set(offsetof(gen::SpellVisualRec, m_stateKit), state);
            if (const uint32_t targeting = visuals.Value(*r, "MissileTargetingKit"))
                set(offsetof(gen::SpellVisualRec, m_missileTargetingKit), targeting);
            if (const auto it = events.find(r->id); it != events.end())
                for (const wdc5::Row* e : it->second)
                {
                    const uint32_t kit = eventTable.Value(*e, "SpellVisualKitID");
                    if (!kit)
                        continue;
                    const int32_t slot = SlotOf(eventTable.Value(*e, "StartEvent"), eventTable.Value(*e, "TargetType"));
                    if (slot < 0)
                    {
                        ++lost.unknownEvents;
                        continue;
                    }
                    int32_t& field = *reinterpret_cast<int32_t*>(rec + slot);
                    // The same kit twice (retail plays one impact kit on the caster's and the target's events): once.
                    if (field == static_cast<int32_t>(kit))
                        continue;
                    set(slot, kit);
                }
            for (int32_t slot : { offsetof(gen::SpellVisualRec, m_precastKit), offsetof(gen::SpellVisualRec, m_castKit),
                                  offsetof(gen::SpellVisualRec, m_impactKit), offsetof(gen::SpellVisualRec, m_stateKit),
                                  offsetof(gen::SpellVisualRec, m_stateDoneKit), offsetof(gen::SpellVisualRec, m_channelKit),
                                  offsetof(gen::SpellVisualRec, m_casterImpactKit), offsetof(gen::SpellVisualRec, m_targetImpactKit),
                                  offsetof(gen::SpellVisualRec, m_missileTargetingKit), offsetof(gen::SpellVisualRec, m_instantAreaKit),
                                  offsetof(gen::SpellVisualRec, m_impactAreaKit), offsetof(gen::SpellVisualRec, m_persistentAreaKit) })
                wantKit(static_cast<uint32_t>(*reinterpret_cast<int32_t*>(rec + slot)));
            // The kits that last on a unit (its aura's state, its channel) and those played at a place (missile
            // targeting, the area kits).
            for (int32_t slot : { offsetof(gen::SpellVisualRec, m_stateKit), offsetof(gen::SpellVisualRec, m_channelKit) })
                if (const int32_t kit = *reinterpret_cast<int32_t*>(rec + slot))
                    lasting.insert(static_cast<uint32_t>(kit));
            for (int32_t slot : { offsetof(gen::SpellVisualRec, m_missileTargetingKit), offsetof(gen::SpellVisualRec, m_instantAreaKit),
                                  offsetof(gen::SpellVisualRec, m_impactAreaKit), offsetof(gen::SpellVisualRec, m_persistentAreaKit) })
                if (const int32_t kit = *reinterpret_cast<int32_t*>(rec + slot))
                    placed.insert(static_cast<uint32_t>(kit));
            out.visuals.push_back(v);
        }

        // The kits the visuals name: one sound, one animation, their model attaches.
        std::unordered_set<uint32_t> builtKits;
        std::unordered_set<uint32_t> attachSeen;
        for (uint32_t kitId : kitOrder)
        {
            if (!kitTable.Find(kitId))
            {
                ++lost.missingRows;
                continue;
            }
            gen::SpellVisualKitRec k{};
            k.m_id = static_cast<int32_t>(kitId);
            k.m_startAnimID = -1;
            k.m_animID = -1;
            Fill(k.m_charProc, 4, -1);
            bool sound = false, anim = false;
            if (const auto it = effects.find(kitId); it != effects.end())
                for (const wdc5::Row* e : it->second)
                {
                    const Table& fx = t[RetailTables::KitEffect];
                    const uint32_t type = fx.Value(*e, "EffectType"), effect = fx.Value(*e, "Effect");
                    if (type == kSound)
                    {
                        if (sound)
                            ++lost.extraSounds;
                        else if (effect)
                            k.m_soundID = static_cast<int32_t>(effect), sound = true;
                    }
                    else if (type == kAnim)
                    {
                        if (anim)
                        {
                            ++lost.extraAnims;
                            continue;
                        }
                        const wdc5::Row* a = animTable.Find(effect);
                        if (!a)
                        {
                            ++lost.missingRows;
                            continue;
                        }
                        anim = true;
                        bool past = false;
                        k.m_startAnimID = ClientAnim(Int16(animTable.Value(*a, "InitialAnimID")), past);
                        k.m_animID = ClientAnim(Int16(animTable.Value(*a, "LoopAnimID")), past);
                        lost.animKits += past || (animTable.Value(*a, "AnimKitID") & 0xFFFF) != 0;
                    }
                    else if (type == kModelAttach)
                    {
                        const wdc5::Row* m = attachTable.Find(effect);
                        if (!m)
                        {
                            ++lost.missingRows;
                            continue;
                        }
                        if (!attachSeen.insert(effect).second)
                        {
                            ++lost.sharedAttaches;
                            continue;
                        }
                        gen::SpellVisualKitModelAttachRec a{};
                        a.m_id = static_cast<int32_t>(effect);
                        a.m_parentSpellVisualKitID = static_cast<int32_t>(kitId);
                        a.m_spellVisualEffectNameID = static_cast<int32_t>(attachTable.Value(*m, "SpellVisualEffectNameID"));
                        a.m_attachmentID = Int8(attachTable.Value(*m, "AttachmentID"));
                        // Retail -1 is the model's origin, the effect following the unit (the parachute of kit 8582
                        // rides with the player); the client's -1 is a place in the world: CGObject_C::PlaySpellVisualKit
                        // (0x00745230, the model attach loop after 0x00745A78) creates a CEffect at the object's
                        // position then (GetPosition, vtable +0x30; flag 0x200), like the kit's world effect +0x38,
                        // and it stays there. On a kit that lasts on a unit (state, channel), the origin becomes the
                        // model's Base (19: its origin, the feet), which PlayEffectName attaches; a one-shot kit (precast,
                        // cast, impact: the effect plays out where it started, and outlives a unit that leaves) and a kit
                        // played at a place keep -1.
                        if (a.m_attachmentID == -1 && lasting.count(kitId) && !placed.count(kitId))
                            a.m_attachmentID = kAttachBase, ++lost.originAttaches;
                        for (int i = 0; i < 3; ++i)
                            a.m_offset[i] = AsFloat(attachTable.Value(*m, "Offset", i));
                        a.m_yaw = AsFloat(attachTable.Value(*m, "Yaw"));
                        a.m_pitch = AsFloat(attachTable.Value(*m, "Pitch"));
                        a.m_roll = AsFloat(attachTable.Value(*m, "Roll"));
                        lost.scaledAttaches += AsFloat(attachTable.Value(*m, "Scale")) != 1.0f;
                        lost.positioners += attachTable.Value(*m, "PositionerID") != 0;
                        lost.delayedAttaches += AsFloat(attachTable.Value(*m, "StartDelay")) != 0.0f;
                        out.attaches.push_back(a);
                        wantName(static_cast<uint32_t>(a.m_spellVisualEffectNameID));
                    }
                    else if (type == kProcedural)
                        ++lost.procedures;
                    else if (type == kCameraEffect)
                        ++lost.cameras;
                    else
                        ++lost.otherEffects;
                }
            out.kits.push_back(k);
            builtKits.insert(kitId);
        }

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
            out.names.push_back(n);
            out.paths.push_back(path);
            out.labels.push_back(label);
        }
        for (size_t i = 0; i < out.names.size(); ++i)
        {
            out.names[i].m_fileName = out.paths[i].c_str();
            out.names[i].m_name = out.labels[i].c_str();
        }
        // The kits are made in the order the visuals name them: by id, as the tables' own rows.
        std::sort(out.kits.begin(), out.kits.end(), [](const auto& a, const auto& b) { return a.m_id < b.m_id; });
        std::sort(out.attaches.begin(), out.attaches.end(), [](const auto& a, const auto& b) { return a.m_id < b.m_id; });
    }
}
