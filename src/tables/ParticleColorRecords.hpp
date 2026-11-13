// SPDX-License-Identifier: GPL-3.0-or-later
// The client's particle colour record (ParticleColor), as Wow.exe 12340 holds it in memory. Field order from the
// recompiled client (WoW/Source/DB/Rec/ParticleColorRec.h: s_numColumns 10, s_rowSize 40), held to Wow.exe by the
// columns and row size its load checks (WowClientDB_Common<ParticleColorRec>::Load 0x0064A0E0, `cmp eax, 0Ah` at +0x12D
// and `cmp eax, 28h` at +0x181) and by the read the client makes: ReplaceParticleColor (0x004EA9E0, the character
// component) takes m_start[i], m_mid[i], m_end[i] as the start, middle and end colours of particle colour index 11 + i of
// an item's or a creature's model (CM2Model::ReplaceParticleColor). No text: the file's row is the record.

#pragma once

#include "gen/Types.gen.hpp"

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
namespace wxl_db2::gen
{
    struct ParticleColorRec
    {
        int32_t m_id; // 0x000
        uint32_t m_start[3]; // 0x004: a colour (CImVector: B, G, R, A bytes) per index 11..13
        uint32_t m_mid[3]; // 0x010
        uint32_t m_end[3]; // 0x01C
    };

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

    static_assert(sizeof(ParticleColorRec) == 0x28);
    static_assert(offsetof(ParticleColorRec, m_mid) == 0x10);
    static_assert(offsetof(ParticleColorRec, m_end) == 0x1C);
    static_assert(offsetof(WowClientDB_ParticleColor, m_records) == 0x1C);
    static_assert(sizeof(WowClientDB_ParticleColor) == 0x24);
}
#pragma pack(pop)
