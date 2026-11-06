// SPDX-License-Identifier: GPL-3.0-or-later
// The retail lighting tables: the light at a place and time, and the light where the camera is.

#pragma once

#include "LightState.hpp"

#include <cstdint>
#include <string>

namespace wxl_db2::light
{
    constexpr float kDayHalfMinutes = 2880.0f; // light rows are keyed in half-minutes of the day

    struct StoreStatus
    {
        bool loaded = false; // every required table decoded
        bool failed = false; // a required table refused; `error` has the decoder's words
        std::string error;
        uint32_t lights = 0, data = 0, params = 0, skyboxes = 0;
    };

    const StoreStatus& Status();

    /// The state at (map, world position, time in half-minutes 0..2880); the first call loads the
    /// tables. Invalid when they are absent or hold nothing for the map.
    LightState Evaluate(int mapId, const float* worldPos, float timeHalfMinutes);

    /// The state of one LightParams set at a time of day (no place, no blend). Invalid when the set is unknown.
    LightState EvaluateSet(uint32_t paramsId, float timeHalfMinutes);

    /// The state at the camera at the world's time of day, refreshed once a frame.
    const LightState& Current();

    /// Current() evaluates as this map id instead of the live one (negative: the live map).
    void SetMapOverride(int mapId);
    int MapOverride();

    /// Current() holds this time of day instead of the world clock (negative: the world clock).
    void SetTimeOverride(float timeHalfMinutes);
    float TimeOverride();

    /// The world's time of day in half-minutes.
    float WorldTimeHalfMinutes();

    /// Registers the per-frame refresh of Current().
    void InstallRefresh();
}
