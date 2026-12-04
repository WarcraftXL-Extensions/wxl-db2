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

    /// A ZoneLight polygon covering (or near) a place.
    struct ZoneHit
    {
        uint32_t zoneId = 0;
        uint32_t lightId = 0;
        uint32_t paramsId = 0; // the Light row's clear-weather set
        float depth = 0.0f;    // yards inside the polygon's edge, negative outside
    };

    /// How far outside its polygon a zone light still reaches, and the width of the fade: as the client's own zone lights
    /// (Wow.exe DayNight::FindAndAddZoneLight 0x0077EED0 and BlendZoneLight 0x007EE6B0): weight (margin + depth) / (2 * margin).
    constexpr float kZoneMargin = 50.0f;

    /// The zone lights of `mapId` whose polygon holds (x, y) within `margin` yards and whose height range holds z, at most
    /// `max` in file order. Loads the tables on the first call.
    uint32_t ZoneLightsAt(int mapId, const float* worldPos, float margin, ZoneHit* out, uint32_t max);

    /// The Light ids the zone lights of `mapId` name (at most `max`); returns how many the map has.
    uint32_t ZoneLightIds(int mapId, uint32_t* out, uint32_t max);

    /// The weight of a zone light at a depth: 0 at `margin` yards outside, 0.5 at the edge, 1 at `margin` inside.
    float ZoneWeight(float depth, float margin = kZoneMargin);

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
