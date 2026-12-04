// SPDX-License-Identifier: GPL-3.0-or-later
// The retail spell visual tables: which catalogue entry each one is, and their loading from the client's files or from
// bytes. The declarations are the catalogue's (catalog/gen); this store only decides which tables it tolerates without.

#include "SpellVisuals.hpp"

#include "catalog/gen/AnimationData.gen.hpp"
#include "catalog/gen/AnimKitSegment.gen.hpp"
#include "catalog/gen/Positioner.gen.hpp"
#include "catalog/gen/PositionerState.gen.hpp"
#include "catalog/gen/PositionerStateEntry.gen.hpp"
#include "catalog/gen/SpellVisual.gen.hpp"
#include "catalog/gen/SpellVisualAnim.gen.hpp"
#include "catalog/gen/SpellVisualEffectName.gen.hpp"
#include "catalog/gen/SpellVisualEvent.gen.hpp"
#include "catalog/gen/SpellVisualKit.gen.hpp"
#include "catalog/gen/SpellVisualKitEffect.gen.hpp"
#include "catalog/gen/SpellVisualKitModelAttach.gen.hpp"
#include "catalog/gen/SpellVisualMissile.gen.hpp"

#include <memory>
#include <utility>

namespace wxl_db2::spellvisual
{
    namespace
    {
        // The entries in Index order.
        constexpr const catalog::Entry* kEntries[RetailTables::Count] = {
            &catalog::kSpellVisual,
            &catalog::kSpellVisualEvent,
            &catalog::kSpellVisualKit,
            &catalog::kSpellVisualKitEffect,
            &catalog::kSpellVisualKitModelAttach,
            &catalog::kSpellVisualEffectName,
            &catalog::kSpellVisualAnim,
            &catalog::kSpellVisualMissile,
            &catalog::kAnimKitSegment,
            &catalog::kAnimationData,
            &catalog::kPositioner,
            &catalog::kPositionerState,
            &catalog::kPositionerStateEntry,
        };

        /// The tables this store tolerates without, whatever the catalogue's `required` says (it says so of every one:
        /// the 12.1.7 export holds them all): SpellVisualMissile, AnimKitSegment, AnimationData and the three positioner
        /// tables. An export before they were read may lack them.
        constexpr bool Optional(int i) { return i >= RetailTables::Missile; }
    }

    const char* RetailTables::FileName(Index i) { return kEntries[i]->definition->filename.data(); }

    bool RetailTables::Load(std::string* error)
    {
        catalog::Held held[Count];
        for (int i = 0; i < Count; ++i)
        {
            std::string* why = !Optional(i) ? error : i == Missile ? &m_missileError : nullptr;
            held[i] = catalog::Hold(*kEntries[i], why);
            if (!held[i] && !Optional(i))
                return false;
        }
        Keep(held);
        return true;
    }

    bool RetailTables::LoadBytes(const std::vector<uint8_t> (&files)[Count], std::string* error)
    {
        catalog::Held held[Count];
        for (int i = 0; i < Count; ++i)
        {
            if (Optional(i) && files[i].empty())
            {
                if (i == Missile)
                    m_missileError = "no file";
                continue;
            }
            std::string* why = !Optional(i) ? error : i == Missile ? &m_missileError : nullptr;
            auto table = std::make_shared<Table>();
            if (table->LoadBytes(*kEntries[i]->definition, files[i].data(), files[i].size(), why))
                held[i] = catalog::Held(std::move(table));
            else if (!Optional(i))
                return false;
        }
        Keep(held);
        return true;
    }

    void RetailTables::Keep(catalog::Held (&held)[Count])
    {
        m_missiles = static_cast<bool>(held[Missile]);
        m_segments = static_cast<bool>(held[AnimSegment]);
        m_animData = static_cast<bool>(held[AnimData]);
        // The positioner tables work together: one missing leaves the three out.
        m_positioners = held[Positioner] && held[PositionerState] && held[PositionerEntry];
        if (!m_positioners)
            for (Index i : { Positioner, PositionerState, PositionerEntry })
                held[i].Reset();
        for (int i = 0; i < Count; ++i)
            m_tables[i] = std::move(held[i]);
    }
}
