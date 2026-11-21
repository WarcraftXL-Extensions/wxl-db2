// SPDX-License-Identifier: GPL-3.0-or-later
// The client's spell visual tables (SpellVisual, SpellVisualKit, SpellVisualEffectName, SpellVisualKitModelAttach)
// joined to the rows the retail spell visual tables make (schemas/spellvisual), when the archives hold them: a retail
// row replaces the client's row of its id (Blizzard kept the ids: 92-98 % of the shared ids hold the same content), the
// client's rows of other ids stay as it loaded them.

#pragma once

#include "tables/NativeTable.hpp"
#include "tables/SpellVisualRecords.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// The tables, in the order of their reports.
    enum class SpellVisualTable : uint8_t
    {
        SpellVisual,
        SpellVisualKit,
        SpellVisualEffectName,
        SpellVisualKitModelAttach,
        Count,
    };

    /// Whether the retail rows join the client's tables (Db2Settings::RetailSpellVisuals; on by default). Set before
    /// the client's tables load.
    void SetRetailSpellVisuals(bool on);

    /// Whether the retail visuals carry their projectile (SpellVisualMissile) and the visual flags the client reads
    /// (Db2Settings::RetailSpellMissiles; on by default). Set before the client's tables load.
    void SetRetailSpellMissiles(bool on);

    /// Whether a retail kit's animation given by its AnimKit (the first segment) or past the client's AnimationData (the
    /// retail fallbacks) is carried (Db2Settings::RetailSpellAnimations; on by default). Set before the client's
    /// tables load.
    void SetRetailSpellAnimations(bool on);

    /// Whether the model attaches the client would put on the unit's feet are moved (Db2Settings::RetailSpellAttachments;
    /// on by default): an origin attach a positioner places on an attachment of the unit, the virtual attachment 56. Set
    /// before the client's tables load.
    void SetRetailSpellAttachments(bool on);

    /// Whether the moments retail fills in ways the client does not play are rearranged (Db2Settings::RetailSpellMoments;
    /// on by default): a moment's second kit joined to its first, the precast kit as the channel kit, a persistent
    /// area's first model as its world effect. Set before the client's tables load.
    void SetRetailSpellMoments(bool on);

    /// Whether the kits of the file no visual reaches are made too (Db2Settings::RetailLoneKits; on by default, card
    /// 830): the prop kits a unit holds (an emote's Emotes.SpellVisualKitID), played by their id. Set before the
    /// client's tables load.
    void SetRetailLoneKits(bool on);

    /// After the client's own load of `table` (`db` its WowClientDB<T>, `stringBytes` its file's string block): the
    /// retail rows joined. The retail tables are read once, on the first of the four loads.
    void JoinSpellVisualTable(SpellVisualTable table, void* db, const char* file, int32_t line, uint32_t stringBytes);

    /// The last join of each table.
    const Report& SpellVisualTableReport(SpellVisualTable table);
    const char* SpellVisualTableName(SpellVisualTable table);

    /// The retail kits joined (ids), for the check after the client built its model attach lists; and how many of
    /// them have model attach rows.
    struct RetailKits
    {
        const int32_t* ids = nullptr;
        uint32_t count = 0;
        uint32_t withAttaches = 0;
        uint32_t attaches = 0;
    };
    RetailKits JoinedRetailKits();

    /// Where the joins' lines go (the four tables' and the translation's summary); none by default.
    void SetSpellVisualLog(LogFn log);

    /// Forgets the retail rows read (tests: each load reads the files again).
    void ResetSpellVisuals();
}
