-- SPDX-License-Identifier: GPL-3.0-or-later
-- AnimationData: an animation's fallback (schemas/spellvisual/SpellVisualKits.cpp).
return {
    table = "AnimationData",
    layout = 0xBBF66A3C, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "animationdata.db2",
    fields = {
        { "Fallback", "fallback", "value" },
    },
}
