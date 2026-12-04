// SPDX-License-Identifier: GPL-3.0-or-later
// The client's lighting records (Light, LightParams, LightSkybox), as Wow.exe 12340 holds them in memory, in the layout
// of src/gen/Types.gen.hpp. Each field sits where the client's code reads it (tests/LightStockTest.cpp reads the bytes):
//  - LightRec, 15 columns, 0x3C bytes: TransformLights (0x007EB010) steps `add edi, 0x3C` over the table's records, writes
//    the position and the falloffs in place (table coordinates to game coordinates, TransformMapCoord 0x007EAF60);
//    GetLightParams (0x007EB180) reads a set at +0x1C + slot * 4; DoAreaLights (0x007F1360) reads the falloff end at +0x18.
//  - LightParamsRec, 9 columns, 0x24 bytes: LoadLightingBands (0x007EBFF0) reads +4 as an integer (the highlight), +8 the
//    skybox, +0xC the cloud type, +0x10 the glow and +0x14..+0x20 the four water alphas.
//  - LightSkyboxRec, 3 columns, 0x0C bytes: SetColors (0x007F3230) reads the name at +4 (the model GetOverrideSky 0x007F30C0
//    opens) and the flags at +8.
// The row sizes are the strides the code above reads; the column counts are those of the recompiled client's records, which
// the client's own .dbc files hold too (tests/LightStockExport.cpp reads 15, 9 and 3 columns in them).

#pragma once

#include "gen/Types.gen.hpp"

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
namespace wxl_db2::gen
{
    struct LightRec
    {
        int32_t m_id; // 0x000
        int32_t m_continentID; // 0x004: the map
        float m_position[3]; // 0x008: game coordinates once TransformLights ran; 0, 0, 0 is the map's global light
        float m_falloffStart; // 0x014: yards
        float m_falloffEnd; // 0x018: yards
        int32_t m_lightParamsID[8]; // 0x01C: clear, clear underwater, storm, storm underwater, death, three more; 0 none
    };

    struct LightParamsRec
    {
        int32_t m_id; // 0x000
        int32_t m_highlightSky; // 0x004
        int32_t m_lightSkyboxID; // 0x008
        int32_t m_cloudTypeID; // 0x00C
        float m_glow; // 0x010
        float m_waterShallowAlpha; // 0x014
        float m_waterDeepAlpha; // 0x018
        float m_oceanShallowAlpha; // 0x01C
        float m_oceanDeepAlpha; // 0x020
    };

    struct LightSkyboxRec
    {
        int32_t m_id; // 0x000
        const char * m_name; // 0x004: the skybox model's path
        int32_t m_flags; // 0x008
    };

    struct IDatabase_Light
    {
        void* const* vftable; // 0x000
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes): g_lightDB 0x00AF4A28,
    /// g_lightParamsDB 0x00AF4A04, g_lightSkyboxDB 0x00AF4998. The readers use +8 the count, +0xC the highest id, +0x10 the
    /// lowest, +0x1C the records (one block) and +0x20 the index by id.
    template <class T>
    struct WowClientDB_Light : WowClientDB_Base, IDatabase_Light
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(sizeof(LightRec) == 0x3C);
    static_assert(offsetof(LightRec, m_position) == 0x08);
    static_assert(offsetof(LightRec, m_falloffStart) == 0x14);
    static_assert(offsetof(LightRec, m_falloffEnd) == 0x18);
    static_assert(offsetof(LightRec, m_lightParamsID) == 0x1C);
    static_assert(sizeof(LightParamsRec) == 0x24);
    static_assert(offsetof(LightParamsRec, m_glow) == 0x10);
    static_assert(offsetof(LightParamsRec, m_oceanDeepAlpha) == 0x20);
    static_assert(sizeof(LightSkyboxRec) == 0x0C);
    static_assert(offsetof(LightSkyboxRec, m_name) == 0x04);
    static_assert(offsetof(LightSkyboxRec, m_flags) == 0x08);
    static_assert(offsetof(WowClientDB_Light<LightRec>, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_Light<LightRec>, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_Light<LightRec>) == 0x24);
}
#pragma pack(pop)
