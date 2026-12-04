-- SPDX-License-Identifier: GPL-3.0-or-later
-- ParticleColor: a particle color set (tables/ParticleColorTables.cpp).
return {
    table = "ParticleColor",
    layout = 0xD58506F1, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "particlecolor.db2",
    fields = {
        { "Start", "start", "value", 3 },
        { "MID", "mid", "value", 3 },
        { "End", "end", "value", 3 },
    },
}
