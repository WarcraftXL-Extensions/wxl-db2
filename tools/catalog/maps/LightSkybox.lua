-- SPDX-License-Identifier: GPL-3.0-or-later
-- LightSkybox: a skybox model (schemas/light). Not required: without it the lights have no skybox.
return {
    table = "LightSkybox",
    layout = 0x9D4956FF, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "lightskybox.db2",
    fields = {
        { "Name", "name", "string" },
        { "Flags", "flags", "value" },
        { "SkyboxFileDataID", "skyboxFileDataId", "value" },
        { "CelestialSkyboxFileDataID", "celestialSkyboxFileDataId", "value" },
    },
}
