// SPDX-License-Identifier: GPL-3.0-or-later
// What the translation looks up by retail ids: a positioner's attachment, a projectile's attachment index, an event's slot.

#include "SpellVisuals.hpp"

#include <cstddef>

namespace wxl_db2::spellvisual
{
    namespace
    {
        // PositionerStateEntry: SrcType 0 the unit the kit plays on, SrcValType 1 an attachment number, 2 a positioner
        // (study 373, 429 of 429 values of type 2 name a Positioner).
        constexpr int32_t kPosOnUnit = 0, kPosValAttachment = 1, kPosValPositioner = 2;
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
        using V = client::SpellVisualRec;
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
}
