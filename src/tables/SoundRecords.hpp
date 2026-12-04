// SPDX-License-Identifier: GPL-3.0-or-later
// The client's sound records and their tables: the SDK's typed views of the 3.3.5 records (wxl/offsets/<Name>Rec.hpp),
// and the WowClientDB<T> container over them. The SDK asserts the record sizes and offsets; the views type every
// pointer member void*, TextOf and FieldOf (TableTexts.hpp) read and write the text ones.
// The loads check the columns and row sizes of Wow.exe 12340 (WowClientDB_Common<T>::Load: ZoneMusic 8 / 0x20 at
// 0x006571D0, SoundAmbience 3 / 0x0C, ZoneIntroMusicTable 5 / 0x14, TerrainType 6 / 0x18, TerrainTypeSounds 1 / 0x04,
// FootstepTerrainLookup 5 / 0x14). TerrainType's LoadRecords (0x00661560) takes 0x1C bytes a record, builds the index
// from +0x18 and generates the id.

#pragma once

#include "client/Types.hpp"

#include "wxl/offsets/FootstepTerrainLookupRec.hpp"
#include "wxl/offsets/SoundAmbienceRec.hpp"
#include "wxl/offsets/TerrainTypeRec.hpp"
#include "wxl/offsets/TerrainTypeSoundsRec.hpp"
#include "wxl/offsets/ZoneIntroMusicTableRec.hpp"
#include "wxl/offsets/ZoneMusicRec.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::client
{
    using wxl::offsets::layout::FootstepTerrainLookupRec;
    using wxl::offsets::layout::SoundAmbienceRec;
    using wxl::offsets::layout::TerrainTypeRec;
    using wxl::offsets::layout::TerrainTypeSoundsRec;
    using wxl::offsets::layout::ZoneIntroMusicTableRec;
    using wxl::offsets::layout::ZoneMusicRec;

#pragma pack(push, 1)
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

    static_assert(offsetof(WowClientDB_Sound<ZoneMusicRec>, m_records) == 0x1C);
    static_assert(offsetof(WowClientDB_Sound<ZoneMusicRec>, m_recordsById) == 0x20);
    static_assert(sizeof(WowClientDB_Sound<ZoneMusicRec>) == 0x24);
#pragma pack(pop)
}
