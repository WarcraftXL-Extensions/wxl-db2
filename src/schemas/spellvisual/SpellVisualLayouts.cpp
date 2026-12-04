// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual tables: their declarations (layouts), and their loading from the client's files or from bytes.

#include "SpellVisuals.hpp"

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
}
