-- SPDX-License-Identifier: GPL-3.0-or-later
-- ZoneLightPoint: a point of a ZoneLight polygon, by the file's relationship block (schemas/light). Not required.
return {
    table = "ZoneLightPoint",
    layout = 0xDE2377FB, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "zonelightpoint.db2",
    fields = {
        { "Pos", "pos", "float", 2 },
        { "PointOrder", "pointOrder", "value" },
    },
    parent = { column = "ZoneLightID", table = "ZoneLight", name = "zoneLightId" },
}
