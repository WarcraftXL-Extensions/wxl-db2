// SPDX-License-Identifier: GPL-3.0-or-later
// The lighting the retail tables prescribe for one place and one moment.

#pragma once

#include <cstdint>

namespace wxl_db2::light
{
    struct Rgb
    {
        float r = 0.0f, g = 0.0f, b = 0.0f;
    };

    /// LightData's named columns blended at one time, plus the LightParams and LightSkybox they name.
    struct LightState
    {
        bool valid = false;
        uint32_t lightId = 0;  // winning Light row
        uint32_t paramsId = 0; // its clear-weather LightParams set

        Rgb direct, ambient;
        Rgb skyTop, skyMiddle, skyBand1, skyBand2, skySmog, skyFog;
        Rgb sunColor, cloudSunColor, cloudEmissive, cloudLayer1Ambient, cloudLayer2Ambient;
        Rgb oceanClose, oceanFar, riverClose, riverFar;
        Rgb shadowColor; // ShadowOpacity as the table stores it (a grey)
        Rgb horizonAmbient, groundAmbient;
        Rgb endFogColor, sunFogColor, fogHeightColor, endFogHeightColor;

        float shadowOpacity = 0.0f;
        float fogEnd = 0.0f, fogScaler = 0.0f, fogDensity = 0.0f;
        float fogHeight = 0.0f, fogHeightScaler = 0.0f, fogHeightDensity = 0.0f;
        float fogZScalar = 0.0f, mainFogStartDist = 0.0f, mainFogEndDist = 0.0f;
        float sunFogAngle = 0.0f, sunFogStrength = 0.0f, cloudDensity = 0.0f;
        float endFogColorDistance = 0.0f, fogStartOffset = 0.0f;
        float fogHeightCoefficients[4]{};
        float mainFogCoefficients[4]{};
        float heightDensityFogCoeff[4]{};

        uint32_t colorGradingFdid = 0, darkerColorGradingFdid = 0;

        // From LightParams.
        uint32_t lightSkyboxId = 0, cloudTypeId = 0, paramsFlags = 0;
        float glow = 0.0f, highlightSky = 0.0f;
        float waterShallowAlpha = 0.0f, waterDeepAlpha = 0.0f;
        float oceanShallowAlpha = 0.0f, oceanDeepAlpha = 0.0f;
        float sunPolar = 0.0f, sunAzimuth = 0.0f;
        float sunAttenuationStart = 0.0f, sunAttenuationEnd = 0.0f;
        float overrideSunPosition[3]{};
        float overrideCelestialSphere[3]{};

        // From LightSkybox.
        uint32_t skyboxFdid = 0, celestialSkyboxFdid = 0, skyboxFlags = 0;
    };
}
