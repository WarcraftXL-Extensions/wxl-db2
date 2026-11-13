// SPDX-License-Identifier: GPL-3.0-or-later
// The client's ParticleColor joined to the retail ParticleColor.db2, when the archives hold it. The retail row wins: it
// replaces the client's row of its id (12.1.7 keeps the client's 106 ids, 281..586; 103 hold the same colours, 3 do not:
// 292, 309, 585), and the ids only retail holds are added (2 120 rows with the copies, ids up to 2 776).
//
// A display's ParticleColorID names one: the character component recolours particle colour indices 11..13 of the model
// from it (ReplaceParticleColor 0x004EA9E0; an item's, AddLink 0x004EAA70, ItemDisplayInfo; a creature's skin,
// ReplaceMonsterSkin 0x004F20C0, CreatureDisplayInfo), and paints them green (0xFF00FF00) when the id is not 0 and the
// table has no row for it. A retail display's id needs its retail row here.

#pragma once

#include "table/Db2Table.hpp"
#include "tables/NativeTable.hpp"
#include "tables/ParticleColorRecords.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2::tables
{
    /// Whether the retail rows join the client's table (Db2Settings::RetailParticleColors). Set before it loads.
    void SetRetailParticleColors(bool on);

    /// The retail table's declaration (12.1.7 layout D58506F1, the id in the id list: Start[3], Mid[3], End[3]; any
    /// layout hash of these fields: an export may rewrite it).
    const Definition& ParticleColorDefinition();

    /// The client's records the retail table makes, by id (one per row, copies included; the rows of id 0, those of the
    /// sections under an encryption key, left out).
    void BuildParticleColors(const Table& retail, std::vector<gen::ParticleColorRec>& out);

    /// After the client's own load of ParticleColor (`db` its WowClientDB<ParticleColorRec>, `stringBytes` its file's
    /// string block): the retail rows joined, each replacing the client's row of its id.
    void JoinParticleColorTable(void* db, const char* file, int32_t line, uint32_t stringBytes);

    const Report& ParticleColorTableReport();

    /// Where the join's lines go; none by default.
    void SetParticleColorLog(LogFn log);
}
