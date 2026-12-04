// SPDX-License-Identifier: GPL-3.0-or-later
// A visual's projectile and the attachments it flies between, made from the retail missile tables.

#include "SpellVisuals.hpp"

#include "SpellVisualBuilder.hpp"

namespace wxl_db2::spellvisual
{
    // A visual's projectile: the first row (by id) of its missile set. Proven field by field on the 1 797 visuals
    // both clients hold with a projectile (wxl_docs/extensions/wxl-db2/retail-conversions.md,
    // test wxl-db2-spell-missile-retail).
    void Builder::Missile(const wdc5::Row& r, client::SpellVisualRec& v)
    {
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
            {
                model = static_cast<int32_t>(effect);
                WantName(effect);
                bareNames.insert(effect);
            }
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
        // Retail sets 0x200 on every projectile (guessed: a retail meaning; the client has no such bit).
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
    }

    // The projectile's attachments: the visual's own (the client's rows match them, not the missile row's), as an
    // index of the client's table, or raw ids under the visual flag 0x200 when the table cannot name one. The
    // client reads them for a projectile and for the precast model of flag 0x20 (SetPrecastMissileModel), and
    // indexes its table with the destination unchecked (CGUnit_C::CreateMissile 0x00733820): never -1 there.
    void Builder::Attachments(const wdc5::Row& r, client::SpellVisualRec& v) const
    {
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
    }
}
