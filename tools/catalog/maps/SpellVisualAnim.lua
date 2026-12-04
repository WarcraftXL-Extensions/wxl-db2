-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualAnim: a kit's animations (schemas/spellvisual/SpellVisualKits.cpp).
return {
    table = "SpellVisualAnim",
    layout = 0xF233613A, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualanim.db2",
    fields = {
        { "InitialAnimID", "initialAnimId", "value" },
        { "LoopAnimID", "loopAnimId", "value" },
        { "AnimKitID", "animKitId", "value" },
    },
}
