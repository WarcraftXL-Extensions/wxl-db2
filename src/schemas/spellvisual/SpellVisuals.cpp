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

        // AnimKitSegment A6C970CA (ParentAnimKitID a field and the relationship).
        constexpr Field kAnimSegmentFields[] = {
            { "ParentAnimKitID" }, { "OrderIndex" }, { "AnimID" }, { "AnimStartTime" }, { "AnimKitConfigID" },
            { "StartCondition" }, { "StartConditionParam" }, { "StartConditionDelay" }, { "EndCondition" },
            { "EndConditionParam" }, { "EndConditionDelay" }, { "Speed" }, { "SegmentFlags" }, { "ForcedVariation" },
            { "OverrideConfigFlags" }, { "LoopToSegmentIndex" }, { "BlendInTimeMs" }, { "BlendOutTimeMs" },
            { "Field_9_0_1_34278_018" },
        };
        // AnimationData BBF66A3C.
        constexpr Field kAnimDataFields[] = { { "Fallback" }, { "BehaviorTier" }, { "BehaviorID" }, { "Flags", 2 } };

        // Positioner E0D4FD55, PositionerState 9CDFBF30, PositionerStateEntry 855AA6BC (study 373, card 640).
        constexpr Field kPositionerFields[] = { { "FirstStateID" }, { "Flags" }, { "StartLife" }, { "StartLifePercent" } };
        constexpr Field kPositionerStateFields[] = {
            { "NextStateID" }, { "TransformMatrixID" }, { "PosEntryID" }, { "RotEntryID" }, { "ScaleEntryID" }, { "Flags" },
            { "EndLife" }, { "EndLifePercent" },
        };
        constexpr Field kPositionerEntryFields[] = {
            { "ParamA" }, { "ParamB" }, { "CurveID" }, { "SrcValType" }, { "SrcVal" }, { "DstValType" }, { "DstVal" },
            { "EntryType" }, { "Style" }, { "SrcType" }, { "DstType" },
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
            { "animkitsegment", "animkitsegment.db2", 0, kAnimSegmentFields },
            { "animationdata", "animationdata.db2", 0, kAnimDataFields },
            { "positioner", "positioner.db2", 0, kPositionerFields },
            { "positionerstate", "positionerstate.db2", 0, kPositionerStateFields },
            { "positionerstateentry", "positionerstateentry.db2", 0, kPositionerEntryFields },
        };

        // M2 attachments (wowdev M2 Attachments): 56 VirtualSpellDirected (Battle for Azeroth on) is computed by the
        // retail engine, no model holds it (the 24 player skeletons deployed hold 0..22, 26..38, 47..49, 53..55, 57,
        // 73, 74); 38 SpellHandDirected is the real point of the same name. A missing attachment puts the effect on
        // the unit's origin: CM2Model::AttachToParent 0x00831630 keeps index 0xFFFF for an id past the lookup or
        // unmapped, which CM2Model::AnimateAttachmentsMT 0x0082E550 draws with the parent's base matrix.
        constexpr int32_t kAttachVirtualSpellDirected = 56, kAttachSpellHandDirected = 38;
        // PositionerStateEntry: SrcType 0 the unit the kit plays on, SrcValType 1 an attachment number, 2 a positioner
        // (study 373, 429 of 429 values of type 2 name a Positioner).
        constexpr int32_t kPosOnUnit = 0, kPosValAttachment = 1, kPosValPositioner = 2;

        // The longest AnimationData fallback chain followed (retail: at most 6 steps down to an id the client has).
        constexpr int kMaxFallbackSteps = 16;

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
        // The animation tables are optional too.
        m_segments = m_tables[AnimSegment].Load(kDefinitions[AnimSegment], nullptr);
        if (!m_segments)
            m_tables[AnimSegment] = Table{};
        m_animData = m_tables[AnimData].Load(kDefinitions[AnimData], nullptr);
        if (!m_animData)
            m_tables[AnimData] = Table{};
        m_positioners = true;
        for (Index i : { Positioner, PositionerState, PositionerEntry })
            m_positioners = m_positioners && m_tables[i].Load(kDefinitions[i], nullptr);
        if (!m_positioners)
            for (Index i : { Positioner, PositionerState, PositionerEntry })
                m_tables[i] = Table{};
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
        m_segments = !files[AnimSegment].empty() &&
                     m_tables[AnimSegment].LoadBytes(kDefinitions[AnimSegment], files[AnimSegment].data(),
                                                     files[AnimSegment].size(), nullptr);
        if (!m_segments)
            m_tables[AnimSegment] = Table{};
        m_animData = !files[AnimData].empty() &&
                     m_tables[AnimData].LoadBytes(kDefinitions[AnimData], files[AnimData].data(), files[AnimData].size(),
                                                  nullptr);
        if (!m_animData)
            m_tables[AnimData] = Table{};
        m_positioners = true;
        for (Index i : { Positioner, PositionerState, PositionerEntry })
            m_positioners = m_positioners && !files[i].empty() &&
                            m_tables[i].LoadBytes(kDefinitions[i], files[i].data(), files[i].size(), nullptr);
        if (!m_positioners)
            for (Index i : { Positioner, PositionerState, PositionerEntry })
                m_tables[i] = Table{};
        return true;
    }

    int32_t PositionerAttachment(const RetailTables& t, uint32_t positioner, bool* transformed)
    {
        if (!t.HasPositioners())
            return kNoAttachment;
        const Table& pos = t[RetailTables::Positioner];
        const Table& states = t[RetailTables::PositionerState];
        const Table& entries = t[RetailTables::PositionerEntry];
        for (int depth = 0; depth < 8 && positioner; ++depth)
        {
            const wdc5::Row* p = pos.Find(positioner);
            const wdc5::Row* s = p ? states.Find(pos.Value(*p, "FirstStateID") & 0xFFFF) : nullptr;
            const wdc5::Row* e = s ? entries.Find(states.Value(*s, "PosEntryID")) : nullptr;
            if (!e)
                return kNoAttachment;
            // Palette integers carry stray high bits: the low byte (u8, i8) or half (i16) only (study 373).
            const int32_t srcValType = static_cast<int8_t>(entries.Value(*e, "SrcValType") & 0xFF);
            const int32_t srcVal = static_cast<int16_t>(entries.Value(*e, "SrcVal") & 0xFFFF);
            const int32_t srcType = static_cast<int8_t>(entries.Value(*e, "SrcType") & 0xFF);
            if (transformed && states.Value(*s, "TransformMatrixID"))
                *transformed = true;
            if (srcValType == kPosValPositioner)
            {
                positioner = static_cast<uint32_t>(srcVal);
                continue;
            }
            if (srcType == kPosOnUnit && srcValType == kPosValAttachment && srcVal >= 0)
                return srcVal;
            return kNoAttachment;
        }
        return kNoAttachment;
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
        // The kit animations (card 640): an AnimKit's first segment, a retail id past the client's through its fallbacks.
        const Table& segmentTable = t[RetailTables::AnimSegment];
        const Table& animDataTable = t[RetailTables::AnimData];
        const bool bySegment = options.anims && t.HasAnimSegments();
        const bool byFallback = options.anims && t.HasAnimData();
        const std::unordered_map<uint32_t, std::vector<const wdc5::Row*>> segmentsOf =
            bySegment ? ByParent(segmentTable) : std::unordered_map<uint32_t, std::vector<const wdc5::Row*>>{};
        // A retail animation id as one the client plays: kept when its AnimationData has it, else (RetailSpellAnimations)
        // the first of its retail fallbacks it has (AnimationData.Fallback; Stand, 0, is none: no cast to see), else -1.
        const auto playable = [&](int32_t anim, bool& lostOne, bool& fellBack) -> int32_t {
            if (anim < 0)
                return -1;
            if (anim <= kClientAnimMax)
                return anim;
            if (byFallback)
            {
                int32_t a = anim;
                for (int step = 0; step < kMaxFallbackSteps && a > kClientAnimMax; ++step)
                {
                    const wdc5::Row* row = animDataTable.Find(static_cast<uint32_t>(a));
                    a = row ? static_cast<int32_t>(animDataTable.Value(*row, "Fallback") & 0xFFFF) : 0;
                }
                if (a > 0 && a <= kClientAnimMax)
                {
                    fellBack = true;
                    return a;
                }
            }
            lostOne = true;
            return -1;
        };
        // The first segment of an animation kit (by OrderIndex, then id), its AnimID; -1 when none.
        const auto firstSegmentAnim = [&](uint32_t animKit) -> int32_t {
            const auto it = segmentsOf.find(animKit);
            if (it == segmentsOf.end() || it->second.empty())
                return -1;
            const wdc5::Row* first = nullptr;
            uint32_t order = 0;
            for (const wdc5::Row* s : it->second)
            {
                const uint32_t o = segmentTable.Value(*s, "OrderIndex");
                if (!first || o < order)
                    first = s, order = o;
            }
            return Int16(segmentTable.Value(*first, "AnimID"));
        };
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
        std::unordered_set<uint32_t> kitSeen, lasting, placed, persistent;
        // Card 640: the kits of a filled moment whose effects join the moment's kit (options.moments).
        std::unordered_map<uint32_t, std::vector<uint32_t>> mergedInto;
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
                if (!field)
                    field = static_cast<int32_t>(kit);
                else if (!options.moments)
                    ++lost.extraKits;
                else
                {
                    // The client plays one kit a moment: the others' effects join it (Blizzard's second area kit,
                    // the impact kits of two targets).
                    std::vector<uint32_t>& extra = mergedInto[static_cast<uint32_t>(field)];
                    if (std::find(extra.begin(), extra.end(), kit) == extra.end())
                        extra.push_back(kit);
                }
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
            // A spell the client channels plays the channel kit (UpdateChannelEffects 0x0072BC70): a visual retail
            // gives none (Blizzard: channelled in 3.3.5, not in retail, its hands in the precast kit) plays its precast
            // kit while channelling. A spell that does not channel never plays that moment.
            if (options.moments && !v.m_channelKit && v.m_precastKit)
                v.m_channelKit = v.m_precastKit, ++lost.channelsFromPrecast;
            if (v.m_persistentAreaKit)
                persistent.insert(static_cast<uint32_t>(v.m_persistentAreaKit));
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

        // Card 830: the kits of the file no visual reaches, the prop kits an extension plays by their id on a unit and
        // holds there (an emote's: its Emotes.SpellVisualKitID); made as kits that last on a unit.
        std::unordered_set<uint32_t> lone;
        if (options.loneKits)
        {
            std::vector<uint32_t> ids;
            for (const wdc5::Row& r : kitTable.Rows())
                if (!kitSeen.count(r.id) && (!options.loneKitWanted || options.loneKitWanted(r.id)))
                    ids.push_back(r.id);
            std::sort(ids.begin(), ids.end());
            for (uint32_t id : ids)
            {
                wantKit(id);
                lone.insert(id);
                lasting.insert(id);
            }
            lost.loneKits = static_cast<uint32_t>(ids.size());
        }
        // The scale of the attaches naming each effect name (card 830): the name takes it when only lone kits' attaches
        // name it, all at the same scale.
        struct NameScale
        {
            bool reached = false; // a visual's kit names it too
            bool agree = true;    // every lone attach at the same scale
            bool any = false;
            float scale = 1.0f;
            uint32_t scaled = 0;  // its attaches of a scale other than 1
        };
        std::unordered_map<uint32_t, NameScale> nameScales;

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
            std::vector<const wdc5::Row*> kitEffects;
            if (const auto it = effects.find(kitId); it != effects.end())
                kitEffects = it->second;
            if (const auto mt = mergedInto.find(kitId); mt != mergedInto.end())
                for (uint32_t extra : mt->second)
                    if (const auto it = effects.find(extra); it != effects.end())
                    {
                        kitEffects.insert(kitEffects.end(), it->second.begin(), it->second.end());
                        ++lost.mergedKits;
                    }
            const size_t firstAttach = out.attaches.size();
            for (const wdc5::Row* e : kitEffects)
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
                        const int32_t initial = Int16(animTable.Value(*a, "InitialAnimID"));
                        const int32_t loop = Int16(animTable.Value(*a, "LoopAnimID"));
                        const uint32_t animKit = animTable.Value(*a, "AnimKitID") & 0xFFFF;
                        if (!options.anims)
                        {
                            bool past = false;
                            k.m_startAnimID = ClientAnim(initial, past);
                            k.m_animID = ClientAnim(loop, past);
                            lost.animKits += past || animKit != 0;
                            continue;
                        }
                        bool lostOne = false, fellBack = false;
                        k.m_startAnimID = playable(initial, lostOne, fellBack);
                        k.m_animID = playable(loop, lostOne, fellBack);
                        // No animation of its own (retail: -1 and -1, the kit's AnimKit plays): the kit's first segment.
                        if (k.m_startAnimID < 0 && k.m_animID < 0 && animKit)
                        {
                            const int32_t segment = firstSegmentAnim(animKit);
                            bool segmentLost = segment < 0;
                            if (segment >= 0)
                                k.m_animID = playable(segment, segmentLost, fellBack);
                            if (k.m_animID >= 0)
                                ++lost.animSegments;
                            lostOne = lostOne || segmentLost;
                        }
                        lost.animFallbacks += fellBack;
                        lost.animKits += lostOne && k.m_startAnimID < 0 && k.m_animID < 0;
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
                        const uint32_t positioner = attachTable.Value(*m, "PositionerID");
                        bool positionLost = positioner != 0;
                        // Card 640: what the client would put on the unit's feet. An origin attach a positioner
                        // places on an attachment of the unit (Blizzard's hands: 23 -> 21, 24 -> 22; Shadow Bolt's
                        // cast: 251 -> 38) goes on that attachment; the virtual 56 on its real 38.
                        if (options.attachments)
                        {
                            if (a.m_attachmentID == -1 && positioner && !placed.count(kitId))
                            {
                                bool transformed = false;
                                const int32_t on = PositionerAttachment(t, positioner, &transformed);
                                if (on != kNoAttachment)
                                {
                                    a.m_attachmentID = on, ++lost.positionedAttaches;
                                    positionLost = transformed;
                                }
                            }
                            if (a.m_attachmentID == kAttachVirtualSpellDirected)
                                a.m_attachmentID = kAttachSpellHandDirected, ++lost.virtualAttaches;
                        }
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
                        const float attachScale = AsFloat(attachTable.Value(*m, "Scale"));
                        lost.scaledAttaches += attachScale != 1.0f;
                        {
                            NameScale& ns = nameScales[static_cast<uint32_t>(a.m_spellVisualEffectNameID)];
                            if (!lone.count(kitId))
                                ns.reached = true;
                            else if (!ns.any)
                                ns.any = true, ns.scale = attachScale;
                            else if (ns.scale != attachScale)
                                ns.agree = false;
                            ns.scaled += attachScale != 1.0f;
                        }
                        lost.positioners += positionLost;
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
            // The dynamic object of a persistent area draws its kit's world effect (else its base effect) and plays
            // its Blizzard procedure and sound, nothing else of the kit: CGDynamicObject_C::GetVisualEffectNameRec
            // 0x00704B30 (+0x38, then +0x14), ObjectVisKitProc 0x00704F60 (CharProc 9, +0x3C). A retail area kit
            // names its models as attaches: the first becomes the world effect.
            if (options.moments && persistent.count(kitId) && !k.m_worldEffect && out.attaches.size() > firstAttach)
                k.m_worldEffect = out.attaches[firstAttach].m_spellVisualEffectNameID, ++lost.areaModels;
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
            out.names[i].m_fileName = out.paths[i].c_str();
            out.names[i].m_name = out.labels[i].c_str();
        }
        // The kits are made in the order the visuals name them: by id, as the tables' own rows.
        std::sort(out.kits.begin(), out.kits.end(), [](const auto& a, const auto& b) { return a.m_id < b.m_id; });
        std::sort(out.attaches.begin(), out.attaches.end(), [](const auto& a, const auto& b) { return a.m_id < b.m_id; });
    }
}
