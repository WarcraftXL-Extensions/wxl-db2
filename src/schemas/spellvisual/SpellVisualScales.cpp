// SPDX-License-Identifier: GPL-3.0-or-later
// The scale of each model attach, which the client's attach has no field for, carried by the effect name it points to.

#include "SpellVisuals.hpp"

#include "SpellVisualBuilder.hpp"

#include "tables/NativeTable.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace wxl_db2::spellvisual
{
    namespace
    {
        // The client's scale = AttachedEffectScale x Scale, held within Min/MaxAllowedScale of the attachment's world
        // scale (CEffect::UpdateAttachment 0x006F8C50); the three multiplied keep that window around the scaled model
        // (guessed: retail applies the attach's scale after its window).
        void ApplyScale(client::SpellVisualEffectNameRec& n, float scale)
        {
            n.m_scale *= scale;
            n.m_minAllowedScale *= scale;
            n.m_maxAllowedScale *= scale;
        }
    }

    // Each made attach whose retail scale is a positive number other than 1 needs an effect name that carries it. A name
    // every attach naming it agrees on, that nothing else uses, takes the scale itself. Any other name gets one copy per
    // scale, the attaches pointing to their copy: a copy keeps the original's model, text and fields, and its id is
    // past every id of the joined SpellVisualEffectName (the retail file's and the client's), in the order of
    // (name id, scale), so the same tables give the same ids. Attaches at 1 stay on the original.
    void Builder::ScaleNames()
    {
        std::unordered_map<uint32_t, size_t> nameAt;
        for (size_t i = 0; i < out.names.size(); ++i)
            nameAt[static_cast<uint32_t>(out.names[i].m_id)] = i;
        const std::unordered_set<uint32_t>* client = options.clientNames;

        // The attaches of each scale, by name id then scale; the names an attach at 1 (or of no usable scale) keeps.
        std::map<uint32_t, std::map<float, std::vector<size_t>>> scaled;
        std::unordered_set<uint32_t> atOne;
        for (size_t i = 0; i < out.attaches.size() && i < attachScales.size(); ++i)
        {
            const uint32_t id = static_cast<uint32_t>(out.attaches[i].m_spellVisualEffectNameID);
            if (!nameAt.count(id))
                continue;
            const float scale = attachScales[i];
            if (scale == 1.0f)
                atOne.insert(id);
            else if (std::isfinite(scale) && scale > 0.0f)
                scaled[id][scale].push_back(i);
            else
            {
                atOne.insert(id);
                ++lost.unscaledAttaches;
            }
        }
        if (scaled.empty())
            return;

        // The first free id: past the largest of the retail file's rows (made or not) and the client's.
        uint64_t next = 0;
        for (const wdc5::Row& r : nameTable.Rows())
            next = std::max<uint64_t>(next, r.id);
        if (client)
            for (uint32_t id : *client)
                next = std::max<uint64_t>(next, id);
        ++next;

        for (const auto& [id, scales] : scaled)
        {
            const size_t at = nameAt[id];
            // Used without an attach's scale: an attach at 1, a projectile's model, a row of the client's own.
            const bool shared = atOne.count(id) || bareNames.count(id) || (client && client->count(id));
            if (scales.size() == 1 && !shared)
            {
                ApplyScale(out.names[at], scales.begin()->first);
                ++lost.foldedNames;
                continue;
            }
            for (const auto& [scale, users] : scales)
            {
                // The index by id of the client's table spans the lowest id to the highest (tables/NativeTable.hpp).
                if (next > static_cast<uint64_t>(std::numeric_limits<int32_t>::max()) ||
                    !tables::IndexSlots(0, static_cast<int32_t>(next)))
                {
                    lost.unscaledAttaches += static_cast<uint32_t>(users.size());
                    continue;
                }
                client::SpellVisualEffectNameRec copy = out.names[at];
                const std::string path = out.paths[at], label = out.labels[at];
                copy.m_id = static_cast<int32_t>(next++);
                ApplyScale(copy, scale);
                for (size_t attach : users)
                    out.attaches[attach].m_spellVisualEffectNameID = copy.m_id;
                out.names.push_back(copy);
                out.paths.push_back(path);
                out.labels.push_back(label);
                ++lost.scaleCopies;
            }
        }
        // An area kit's world effect is the name of its first attach, scale and all.
        for (const auto& [kit, attach] : worldEffects)
            out.kits[kit].m_worldEffect = out.attaches[attach].m_spellVisualEffectNameID;
    }
}
