// SPDX-License-Identifier: GPL-3.0-or-later
// The client's SpellVisual rows made from the retail visuals and their events, and the lone kits no visual reaches.

#include "SpellVisuals.hpp"

#include "SpellVisualBuilder.hpp"

#include <algorithm>
#include <cstddef>

namespace wxl_db2::spellvisual
{
    void Builder::Visuals()
    {
                std::vector<const wdc5::Row*> visualRows;
        for (const wdc5::Row& r : visuals.Rows())
            visualRows.push_back(&r);
        std::sort(visualRows.begin(), visualRows.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
        const Table& eventTable = t[RetailTables::Event];
        for (const wdc5::Row* r : visualRows)
        {
            client::SpellVisualRec v{};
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
                Attachments(*r, v);
                if (t.HasMissiles())
                    Missile(*r, v);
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
                set(offsetof(client::SpellVisualRec, m_stateKit), state);
            if (const uint32_t targeting = visuals.Value(*r, "MissileTargetingKit"))
                set(offsetof(client::SpellVisualRec, m_missileTargetingKit), targeting);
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
            for (int32_t slot : { offsetof(client::SpellVisualRec, m_precastKit), offsetof(client::SpellVisualRec, m_castKit),
                                  offsetof(client::SpellVisualRec, m_impactKit), offsetof(client::SpellVisualRec, m_stateKit),
                                  offsetof(client::SpellVisualRec, m_stateDoneKit), offsetof(client::SpellVisualRec, m_channelKit),
                                  offsetof(client::SpellVisualRec, m_casterImpactKit), offsetof(client::SpellVisualRec, m_targetImpactKit),
                                  offsetof(client::SpellVisualRec, m_missileTargetingKit), offsetof(client::SpellVisualRec, m_instantAreaKit),
                                  offsetof(client::SpellVisualRec, m_impactAreaKit), offsetof(client::SpellVisualRec, m_persistentAreaKit) })
                WantKit(static_cast<uint32_t>(*reinterpret_cast<int32_t*>(rec + slot)));
            // A spell the client channels plays the channel kit (UpdateChannelEffects 0x0072BC70): a visual retail
            // gives none (Blizzard: channelled in 3.3.5, not in retail, its hands in the precast kit) plays its precast
            // kit while channelling. A spell that does not channel never plays that moment.
            if (options.moments && !v.m_channelKit && v.m_precastKit)
                v.m_channelKit = v.m_precastKit, ++lost.channelsFromPrecast;
            if (v.m_persistentAreaKit)
                persistent.insert(static_cast<uint32_t>(v.m_persistentAreaKit));
            // The kits that last on a unit (its aura's state, its channel) and those played at a place (missile
            // targeting, the area kits).
            for (int32_t slot : { offsetof(client::SpellVisualRec, m_stateKit), offsetof(client::SpellVisualRec, m_channelKit) })
                if (const int32_t kit = *reinterpret_cast<int32_t*>(rec + slot))
                    lasting.insert(static_cast<uint32_t>(kit));
            for (int32_t slot : { offsetof(client::SpellVisualRec, m_missileTargetingKit), offsetof(client::SpellVisualRec, m_instantAreaKit),
                                  offsetof(client::SpellVisualRec, m_impactAreaKit), offsetof(client::SpellVisualRec, m_persistentAreaKit) })
                if (const int32_t kit = *reinterpret_cast<int32_t*>(rec + slot))
                    placed.insert(static_cast<uint32_t>(kit));
            out.visuals.push_back(v);
        }
    }

    void Builder::LoneKits()
    {
        // The kits of the file no visual reaches, the prop kits an extension plays by their id on a unit and
        // holds there (an emote's: its Emotes.SpellVisualKitID); made as kits that last on a unit.
        if (options.loneKits)
        {
            std::vector<uint32_t> ids;
            for (const wdc5::Row& r : kitTable.Rows())
                if (!kitSeen.count(r.id) && (!options.loneKitWanted || options.loneKitWanted(r.id)))
                    ids.push_back(r.id);
            std::sort(ids.begin(), ids.end());
            for (uint32_t id : ids)
            {
                WantKit(id);
                lasting.insert(id);
            }
            lost.loneKits = static_cast<uint32_t>(ids.size());
        }
    }
}
