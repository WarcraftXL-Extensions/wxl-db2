// SPDX-License-Identifier: GPL-3.0-or-later
// The client's sound records and their tables, in the layout of src/gen/Types.gen.hpp (tools/bindings reads both).
// Written from the recompiled client's records (WoW/Source/DB/Rec/*.h), held to Wow.exe 12340 by the columns and
// row sizes its loads check (WowClientDB_Common<T>::Load: ZoneMusic 8 / 0x20 at 0x006571D0, SoundAmbience 3 / 0x0C,
// ZoneIntroMusicTable 5 / 0x14, TerrainType 6 / 0x18, TerrainTypeSounds 1 / 0x04, FootstepTerrainLookup 5 / 0x14) and
// by TerrainType's LoadRecords (0x00661560: 0x1C bytes a record, the index built from +0x18, the generated id).

#pragma once

#include "gen/Types.gen.hpp"

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
namespace wxl_db2::gen
{
    struct ZoneMusicRec
    {
        int32_t m_id; // 0x000
        const char * m_setName; // 0x004
        int32_t m_silenceIntervalMin[2]; // 0x008
        int32_t m_silenceIntervalMax[2]; // 0x010
        int32_t m_sounds[2]; // 0x018
    };

    struct SoundAmbienceRec
    {
        int32_t m_id; // 0x000
        int32_t m_ambienceID[2]; // 0x004
    };

    struct ZoneIntroMusicTableRec
    {
        int32_t m_id; // 0x000
        const char * m_name; // 0x004
        int32_t m_soundID; // 0x008
        int32_t m_priority; // 0x00C
        int32_t m_minDelayMinutes; // 0x010
    };

    struct TerrainTypeRec
    {
        int32_t m_terrainID; // 0x000
        const char * m_terrainDesc; // 0x004
        int32_t m_footstepSprayRun; // 0x008
        int32_t m_footstepSprayWalk; // 0x00C
        int32_t m_soundID; // 0x010
        int32_t m_flags; // 0x014
        int32_t m_generatedID; // 0x018
    };

    struct TerrainTypeSoundsRec
    {
        int32_t m_id; // 0x000
    };

    struct FootstepTerrainLookupRec
    {
        int32_t m_id; // 0x000
        int32_t m_creatureFootstepID; // 0x004
        int32_t m_terrainSoundID; // 0x008
        int32_t m_soundID; // 0x00C
        int32_t m_soundIdsplash; // 0x010
    };

    struct IDatabase_Sound
    {
        void* const* vftable; // 0x000
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes).
    template <class T>
    struct WowClientDB_Sound : WowClientDB_Base, IDatabase_Sound
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(sizeof(ZoneMusicRec) == 0x20);
    static_assert(sizeof(SoundAmbienceRec) == 0xC);
    static_assert(sizeof(ZoneIntroMusicTableRec) == 0x14);
    static_assert(sizeof(TerrainTypeRec) == 0x1C);
    static_assert(sizeof(TerrainTypeSoundsRec) == 0x4);
    static_assert(sizeof(FootstepTerrainLookupRec) == 0x14);
    static_assert(offsetof(TerrainTypeRec, m_generatedID) == 0x18);
    static_assert(offsetof(WowClientDB_Sound<ZoneMusicRec>, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_Sound<ZoneMusicRec>, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_Sound<ZoneMusicRec>) == 0x24);
}
#pragma pack(pop)
