-- SPDX-License-Identifier: GPL-3.0-or-later
-- ZoneLight: a polygon of a map lit by a Light row (schemas/light). Not required.
return {
    table = "ZoneLight",
    layout = 0x94CE95E0, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "zonelight.db2",
    fields = {
        { "MapID", "mapId", "value" },
        { "LightID", "lightId", "value" },
        { "Zmin", "zmin", "float" },
        { "Zmax", "zmax", "float" },
    },
}
