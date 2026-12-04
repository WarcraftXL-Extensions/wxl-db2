-- SPDX-License-Identifier: GPL-3.0-or-later
-- Light: a light of a map: its place, falloff and LightParams sets (schemas/light).
return {
    table = "Light",
    layout = 0x5F16BC84, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "light.db2",
    fields = {
        { "GameCoords", "gameCoords", "float", 3 },
        { "GameFalloffStart", "gameFalloffStart", "float" },
        { "GameFalloffEnd", "gameFalloffEnd", "float" },
        { "ContinentID", "continentId", "value" },
        { "LightParamsID", "lightParamsId", "value", 8 },
    },
}
