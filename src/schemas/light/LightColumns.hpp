// SPDX-License-Identifier: GPL-3.0-or-later
// Which table column fills which LightState member.

#pragma once

#include "LightState.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace wxl_db2::light
{
    template <class T>
    struct Column
    {
        std::string_view name;
        T LightState::*member;
    };

    using ColorColumn = Column<Rgb>;
    using FloatColumn = Column<float>;
    using IdColumn = Column<uint32_t>;
    template <size_t N>
    using ArrayColumn = Column<float[N]>;

    // LightData: blended between the two day stamps around the asked time.
    inline constexpr ColorColumn kDataColors[] = {
        { "DirectColor", &LightState::direct },
        { "AmbientColor", &LightState::ambient },
        { "SkyTopColor", &LightState::skyTop },
        { "SkyMiddleColor", &LightState::skyMiddle },
        { "SkyBand1Color", &LightState::skyBand1 },
        { "SkyBand2Color", &LightState::skyBand2 },
        { "SkySmogColor", &LightState::skySmog },
        { "SkyFogColor", &LightState::skyFog },
        { "SunColor", &LightState::sunColor },
        { "CloudSunColor", &LightState::cloudSunColor },
        { "CloudEmissiveColor", &LightState::cloudEmissive },
        { "CloudLayer1AmbientColor", &LightState::cloudLayer1Ambient },
        { "CloudLayer2AmbientColor", &LightState::cloudLayer2Ambient },
        { "ShadowOpacity", &LightState::shadowColor },
        { "OceanCloseColor", &LightState::oceanClose },
        { "OceanFarColor", &LightState::oceanFar },
        { "RiverCloseColor", &LightState::riverClose },
        { "RiverFarColor", &LightState::riverFar },
        { "HorizonAmbientColor", &LightState::horizonAmbient },
        { "GroundAmbientColor", &LightState::groundAmbient },
        { "EndFogColor", &LightState::endFogColor },
        { "SunFogColor", &LightState::sunFogColor },
        { "FogHeightColor", &LightState::fogHeightColor },
        { "EndFogHeightColor", &LightState::endFogHeightColor },
    };

    inline constexpr FloatColumn kDataFloats[] = {
        { "FogEnd", &LightState::fogEnd },
        { "FogScaler", &LightState::fogScaler },
        { "FogDensity", &LightState::fogDensity },
        { "FogHeight", &LightState::fogHeight },
        { "FogHeightScaler", &LightState::fogHeightScaler },
        { "FogHeightDensity", &LightState::fogHeightDensity },
        { "FogZScalar", &LightState::fogZScalar },
        { "MainFogStartDist", &LightState::mainFogStartDist },
        { "MainFogEndDist", &LightState::mainFogEndDist },
        { "SunFogAngle", &LightState::sunFogAngle },
        { "SunFogStrength", &LightState::sunFogStrength },
        { "CloudDensity", &LightState::cloudDensity },
        { "EndFogColorDistance", &LightState::endFogColorDistance },
        { "FogStartOffset", &LightState::fogStartOffset },
    };

    inline constexpr ArrayColumn<4> kDataCurves[] = {
        { "FogHeightCoefficients", &LightState::fogHeightCoefficients },
        { "MainFogCoefficients", &LightState::mainFogCoefficients },
        { "HeightDensityFogCoeff", &LightState::heightDensityFogCoeff },
    };

    // Ids do not blend: the nearer stamp's value wins.
    inline constexpr IdColumn kDataIds[] = {
        { "ColorGradingFileDataID", &LightState::colorGradingFdid },
        { "DarkerColorGradingFileDataID", &LightState::darkerColorGradingFdid },
    };

    // LightParams and LightSkybox: read from the winning set, not blended.
    inline constexpr IdColumn kParamsIds[] = {
        { "LightSkyboxID", &LightState::lightSkyboxId },
        { "CloudTypeID", &LightState::cloudTypeId },
        { "Flags", &LightState::paramsFlags },
    };

    inline constexpr FloatColumn kParamsFloats[] = {
        { "Glow", &LightState::glow },
        { "WaterShallowAlpha", &LightState::waterShallowAlpha },
        { "WaterDeepAlpha", &LightState::waterDeepAlpha },
        { "OceanShallowAlpha", &LightState::oceanShallowAlpha },
        { "OceanDeepAlpha", &LightState::oceanDeepAlpha },
        { "SunPolar", &LightState::sunPolar },
        { "SunAzimuth", &LightState::sunAzimuth },
        { "SunAttenuationStart", &LightState::sunAttenuationStart },
        { "SunAttenuationEnd", &LightState::sunAttenuationEnd },
    };

    // Integer columns the state holds as floats (HighlightSky is a 0 or 1 flag): converted by value, not reinterpreted.
    inline constexpr FloatColumn kParamsIntegers[] = {
        { "HighlightSky", &LightState::highlightSky },
    };

    inline constexpr ArrayColumn<3> kParamsVectors[] = {
        { "OverrideSunPosition", &LightState::overrideSunPosition },
        { "OverrideCelestialSphere", &LightState::overrideCelestialSphere },
    };

    inline constexpr IdColumn kSkyboxIds[] = {
        { "SkyboxFileDataID", &LightState::skyboxFdid },
        { "CelestialSkyboxFileDataID", &LightState::celestialSkyboxFdid },
        { "Flags", &LightState::skyboxFlags },
    };
}
