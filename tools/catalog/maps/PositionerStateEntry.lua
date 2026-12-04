-- SPDX-License-Identifier: GPL-3.0-or-later
-- PositionerStateEntry: a positioner state's entry (schemas/spellvisual/SpellVisualLookups.cpp).
return {
    table = "PositionerStateEntry",
    layout = 0x855AA6BC, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "positionerstateentry.db2",
    fields = {
        { "SrcValType", "srcValType", "value" },
        { "SrcVal", "srcVal", "value" },
        { "SrcType", "srcType", "value" },
    },
}
