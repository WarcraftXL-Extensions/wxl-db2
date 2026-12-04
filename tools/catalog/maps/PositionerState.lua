-- SPDX-License-Identifier: GPL-3.0-or-later
-- PositionerState: a positioner state (schemas/spellvisual/SpellVisualLookups.cpp, the character creation scene).
return {
    table = "PositionerState",
    layout = 0x9CDFBF30, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "positionerstate.db2",
    fields = {
        { "TransformMatrixID", "transformMatrixId", "value" },
        { "PosEntryID", "posEntryId", "value" },
        { "NextStateID", "nextStateId", "value" },
        { "RotEntryID", "rotEntryId", "value" },
        { "ScaleEntryID", "scaleEntryId", "value" },
        { "Flags", "flags", "value" },
        { "EndLife", "endLife", "float" },
    },
}
