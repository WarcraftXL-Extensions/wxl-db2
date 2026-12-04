// SPDX-License-Identifier: GPL-3.0-or-later
// The client's SpellVisualKit and model attach rows made from the kits the visuals name, with their sound and animation.

#include "SpellVisuals.hpp"

#include "SpellVisualBuilder.hpp"

#include <algorithm>

namespace wxl_db2::spellvisual
{
    namespace
    {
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

        void Fill(int32_t* p, size_t n, int32_t v) { std::fill(p, p + n, v); }
    }

    // A retail animation id as one the client plays: kept when its AnimationData has it, else (RetailSpellAnimations)
    // the first of its retail fallbacks it has (AnimationData.Fallback; Stand, 0, is none: no cast to see), else -1.
    int32_t Builder::Playable(int32_t anim, bool& lostOne, bool& fellBack) const
    {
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
    }

    // The first segment of an animation kit (by OrderIndex, then id), its AnimID; -1 when none.
    int32_t Builder::FirstSegmentAnim(uint32_t animKit) const
    {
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
    }

    void Builder::Kits()
    {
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
                    k.m_startAnimID = Playable(initial, lostOne, fellBack);
                    k.m_animID = Playable(loop, lostOne, fellBack);
                    // No animation of its own (retail: -1 and -1, the kit's AnimKit plays): the kit's first segment.
                    if (k.m_startAnimID < 0 && k.m_animID < 0 && animKit)
                    {
                        const int32_t segment = FirstSegmentAnim(animKit);
                        bool segmentLost = segment < 0;
                        if (segment >= 0)
                            k.m_animID = Playable(segment, segmentLost, fellBack);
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
                    WantName(static_cast<uint32_t>(a.m_spellVisualEffectNameID));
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
    }
}
