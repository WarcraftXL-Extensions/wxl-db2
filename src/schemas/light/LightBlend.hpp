// SPDX-License-Identifier: GPL-3.0-or-later
// A parameter set's day-curve at one time, and the crossfade between two states.

#pragma once

#include "LightTables.hpp"

namespace wxl_db2::light
{
    /// The set's two day stamps around `time`, interpolated (the day wraps at midnight). False when
    /// the set has no LightData row.
    bool EvaluateParams(const LightTables& tables, uint32_t paramsId, float time, LightState& out);

    /// Moves `state`'s LightData values towards `target` by `t` (0..1); ids switch at the midpoint.
    void LerpState(LightState& state, const LightState& target, float t);

    /// Copies the LightParams and LightSkybox values of `state.paramsId` into `state`.
    void FillFromParams(const LightTables& tables, LightState& state);
}
