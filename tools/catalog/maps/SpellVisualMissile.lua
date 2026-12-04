-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualMissile: a missile of a missile set, by the file's relationship block (the set id SpellVisual names; no
-- table holds the sets) (schemas/spellvisual/SpellVisualMissiles.cpp).
return {
    table = "SpellVisualMissile",
    layout = 0xEC765EB2, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualmissile.db2",
    fields = {
        { "SpellVisualEffectNameID", "spellVisualEffectNameId", "value" },
        { "SoundEntriesID", "soundEntriesId", "value" },
        { "CastPositionerID", "castPositionerId", "value" },
        { "ImpactPositionerID", "impactPositionerId", "value" },
        { "FollowGroundHeight", "followGroundHeight", "value" },
        { "FollowGroundDropSpeed", "followGroundDropSpeed", "value" },
        { "FollowGroundApproach", "followGroundApproach", "value" },
        { "Flags", "flags", "value" },
        { "SpellMissileMotionID", "spellMissileMotionId", "value" },
    },
    parent = { column = "SpellVisualMissileSetID", table = "SpellVisualMissileSet", name = "spellVisualMissileSetId" },
}
