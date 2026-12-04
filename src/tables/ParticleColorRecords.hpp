// SPDX-License-Identifier: GPL-3.0-or-later
// The client's particle colour record (ParticleColor): the SDK's typed view of the record as Wow.exe 12340 holds it in
// memory (wxl/offsets/ParticleColorRec.hpp), and the WowClientDB<ParticleColorRec> container over it. The SDK asserts
// the record size and offsets. The load checks the columns and row size (WowClientDB_Common<ParticleColorRec>::Load
// 0x0064A0E0, `cmp eax, 0Ah` at +0x12D and `cmp eax, 28h` at +0x181). ReplaceParticleColor (0x004EA9E0, the character
// component) takes m_start[i], m_mid[i], m_end[i] as the start, middle and end colours of particle colour index 11 + i
// of an item's or a creature's model (CM2Model::ReplaceParticleColor). No text: the file's row is the record.

#pragma once

#include "client/Types.hpp"

#include "wxl/offsets/ParticleColorRec.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::client
{
    using wxl::offsets::layout::ParticleColorRec;

#pragma pack(push, 1)
    /// WowClientDB<ParticleColorRec> (the layout of every WowClientDB<T>, 0x24 bytes).
    struct IDatabase_ParticleColor
    {
        void* const* vftable; // 0x000
    };

    struct WowClientDB_ParticleColor : WowClientDB_Base, IDatabase_ParticleColor
    {
        ParticleColorRec * m_records; // 0x01C
        ParticleColorRec ** m_recordsById; // 0x020
    };

    static_assert(offsetof(WowClientDB_ParticleColor, m_records) == 0x1C);
    static_assert(sizeof(WowClientDB_ParticleColor) == 0x24);
#pragma pack(pop)
}
