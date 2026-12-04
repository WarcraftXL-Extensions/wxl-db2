-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisual: a spell visual: its kits, missile and attachments (schemas/spellvisual/SpellVisualRows.cpp,
-- SpellVisualMissiles.cpp).
return {
    table = "SpellVisual",
    layout = 0x4B85C90F, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisual.db2",
    fields = {
        { "MissileCastOffset", "missileCastOffset", "float", 3 },
        { "MissileImpactOffset", "missileImpactOffset", "float", 3 },
        { "StateKit", "stateKit", "value" },
        { "AnimEventSoundID", "animEventSoundId", "value" },
        { "Flags", "flags", "value" },
        { "MissileAttachment", "missileAttachment", "value" },
        { "MissileDestinationAttachment", "missileDestinationAttachment", "value" },
        { "MissileCastPositionerID", "missileCastPositionerId", "value" },
        { "MissileImpactPositionerID", "missileImpactPositionerId", "value" },
        { "MissileTargetingKit", "missileTargetingKit", "value" },
        { "SpellVisualMissileSetID", "spellVisualMissileSetId", "value" },
    },
}
