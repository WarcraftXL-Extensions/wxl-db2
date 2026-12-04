-- SPDX-License-Identifier: GPL-3.0-or-later
-- LightParams: a light's settings: sky, clouds, water, sun (schemas/light).
return {
    table = "LightParams",
    layout = 0xA7F31923, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "lightparams.db2",
    fields = {
        { "OverrideCelestialSphere", "overrideCelestialSphere", "float", 3 },
        { "OverrideSunPosition", "overrideSunPosition", "float", 3 },
        { "HighlightSky", "highlightSky", "value" },
        { "LightSkyboxID", "lightSkyboxId", "value" },
        { "CloudTypeID", "cloudTypeId", "value" },
        { "Glow", "glow", "float" },
        { "WaterShallowAlpha", "waterShallowAlpha", "float" },
        { "WaterDeepAlpha", "waterDeepAlpha", "float" },
        { "OceanShallowAlpha", "oceanShallowAlpha", "float" },
        { "OceanDeepAlpha", "oceanDeepAlpha", "float" },
        { "Flags", "flags", "value" },
        { "SunPolar", "sunPolar", "float" },
        { "SunAzimuth", "sunAzimuth", "float" },
        { "SunAttenuationStart", "sunAttenuationStart", "float" },
        { "SunAttenuationEnd", "sunAttenuationEnd", "float" },
    },
}
