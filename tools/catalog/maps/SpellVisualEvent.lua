-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualEvent: a spell visual's kit at an event, by the file's relationship block
-- (schemas/spellvisual/SpellVisualRows.cpp).
return {
    table = "SpellVisualEvent",
    layout = 0x865F512E, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualevent.db2",
    fields = {
        { "StartEvent", "startEvent", "value" },
        { "TargetType", "targetType", "value" },
        { "SpellVisualKitID", "spellVisualKitId", "value" },
    },
    parent = { column = "SpellVisualID", table = "SpellVisual", name = "spellVisualId" },
}
