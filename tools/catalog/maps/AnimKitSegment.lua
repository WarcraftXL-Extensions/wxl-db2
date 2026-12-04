-- SPDX-License-Identifier: GPL-3.0-or-later
-- AnimKitSegment: a segment of an animation kit (schemas/spellvisual/SpellVisualKits.cpp: a kit's first animation).
return {
    table = "AnimKitSegment",
    layout = 0xA6C970CA, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "animkitsegment.db2",
    fields = {
        { "OrderIndex", "orderIndex", "value" },
        { "AnimID", "animId", "value" },
    },
    parent = { column = "ParentAnimKitID", table = "AnimKit", name = "parentAnimKitId" },
}
