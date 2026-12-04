-- SPDX-License-Identifier: GPL-3.0-or-later
-- Positioner: a positioner's first state and flags (schemas/spellvisual/SpellVisualLookups.cpp, the character creation
-- scene).
return {
    table = "Positioner",
    layout = 0xE0D4FD55, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "positioner.db2",
    fields = {
        { "FirstStateID", "firstStateId", "value" },
        { "Flags", "flags", "value" },
    },
}
