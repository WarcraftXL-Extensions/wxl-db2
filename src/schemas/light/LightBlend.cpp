// SPDX-License-Identifier: GPL-3.0-or-later
// Reading LightData, LightParams and LightSkybox rows into a LightState, and blending states.

#include "LightBlend.hpp"

#include <bit>

namespace wxl_db2::light
{
    namespace
    {
        constexpr float kChannelMax = 255.0f;
        constexpr float kIdSwitchPoint = 0.5f;

        float AsFloat(uint32_t v) { return std::bit_cast<float>(v); }

        /// Table colours are packed 0xRRGGBB.
        Rgb Color(uint32_t v)
        {
            return { static_cast<float>((v >> 16) & 0xFF) / kChannelMax,
                     static_cast<float>((v >> 8) & 0xFF) / kChannelMax,
                     static_cast<float>(v & 0xFF) / kChannelMax };
        }

        float Lerp(float a, float b, float t) { return a + (b - a) * t; }

        Rgb Lerp(const Rgb& a, const Rgb& b, float t) { return { Lerp(a.r, b.r, t), Lerp(a.g, b.g, t), Lerp(a.b, b.b, t) }; }

        void FillFromData(const LightTables& tables, const wdc5::Row& row, LightState& state)
        {
            const Table& t = *tables.data;
            for (size_t i = 0; i < std::size(kDataColors); ++i)
                state.*kDataColors[i].member = Color(t.Value(row, tables.dataColors[i]));
            for (size_t i = 0; i < std::size(kDataFloats); ++i)
                state.*kDataFloats[i].member = AsFloat(t.Value(row, tables.dataFloats[i]));
            for (size_t i = 0; i < std::size(kDataCurves); ++i)
            {
                float* values = state.*kDataCurves[i].member;
                for (size_t e = 0; e < std::size(state.*kDataCurves[i].member); ++e)
                    values[e] = AsFloat(t.Value(row, tables.dataCurves[i], e));
            }
            for (size_t i = 0; i < std::size(kDataIds); ++i)
                state.*kDataIds[i].member = t.Value(row, tables.dataIds[i]);
            state.shadowOpacity = state.shadowColor.r;
        }
    }

    void LerpState(LightState& state, const LightState& target, float t)
    {
        for (const ColorColumn& column : kDataColors)
            state.*column.member = Lerp(state.*column.member, target.*column.member, t);
        for (const FloatColumn& column : kDataFloats)
            state.*column.member = Lerp(state.*column.member, target.*column.member, t);
        for (const ArrayColumn<4>& column : kDataCurves)
        {
            float* values = state.*column.member;
            const float* targets = target.*column.member;
            for (size_t e = 0; e < std::size(state.*column.member); ++e) values[e] = Lerp(values[e], targets[e], t);
        }
        state.shadowOpacity = state.shadowColor.r;
        if (t < kIdSwitchPoint) return;
        for (const IdColumn& column : kDataIds) state.*column.member = target.*column.member;
    }

    bool EvaluateParams(const LightTables& tables, uint32_t paramsId, float time, LightState& out)
    {
        const auto it = tables.dayCurves.find(paramsId);
        if (it == tables.dayCurves.end() || it->second.empty()) return false;
        const std::vector<DayStamp>& stamps = it->second;

        const DayStamp* before = &stamps.back();
        const DayStamp* after = &stamps.front();
        for (const DayStamp& stamp : stamps)
        {
            const float stampTime = static_cast<float>(stamp.time);
            if (stampTime <= time) before = &stamp;
            if (stampTime > time)
            {
                after = &stamp;
                break;
            }
        }

        FillFromData(tables, *before->row, out);
        if (before != after)
        {
            const float t0 = static_cast<float>(before->time);
            const float t1 = static_cast<float>(after->time);
            const float span = t1 > t0 ? t1 - t0 : t1 + kDayHalfMinutes - t0;
            const float elapsed = time >= t0 ? time - t0 : time + kDayHalfMinutes - t0;
            LightState next;
            FillFromData(tables, *after->row, next);
            LerpState(out, next, span > 0.0f ? elapsed / span : 0.0f);
        }
        out.paramsId = paramsId;
        return true;
    }

    void FillFromParams(const LightTables& tables, LightState& state)
    {
        const Table& t = *tables.params;
        const wdc5::Row* row = t.Find(state.paramsId);
        if (!row) return;
        for (size_t i = 0; i < std::size(kParamsIds); ++i)
            state.*kParamsIds[i].member = t.Value(*row, tables.paramsIds[i]);
        for (size_t i = 0; i < std::size(kParamsFloats); ++i)
            state.*kParamsFloats[i].member = AsFloat(t.Value(*row, tables.paramsFloats[i]));
        for (size_t i = 0; i < std::size(kParamsIntegers); ++i)
            state.*kParamsIntegers[i].member = static_cast<float>(t.Value(*row, tables.paramsIntegers[i]));
        for (size_t i = 0; i < std::size(kParamsVectors); ++i)
        {
            float* values = state.*kParamsVectors[i].member;
            for (size_t e = 0; e < std::size(state.*kParamsVectors[i].member); ++e)
                values[e] = AsFloat(t.Value(*row, tables.paramsVectors[i], e));
        }

        if (!state.lightSkyboxId) return;
        const wdc5::Row* sky = tables.skybox->Find(state.lightSkyboxId);
        if (!sky) return;
        for (size_t i = 0; i < std::size(kSkyboxIds); ++i)
            state.*kSkyboxIds[i].member = tables.skybox->Value(*sky, tables.skyboxIds[i]);
    }
}
