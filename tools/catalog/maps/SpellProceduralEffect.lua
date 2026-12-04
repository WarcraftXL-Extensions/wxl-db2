-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellProceduralEffect: a kit's procedural effect, its type and four parameters (the character creation scene:
-- type 14, the character's transparency).
return {
    table = "SpellProceduralEffect",
    layout = 0xB442AB81, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\spellproceduraleffect.db2",
    fields = {
        { "Type", "type", "value" },
        { "Value", "value", "float", 4 },
    },
}
