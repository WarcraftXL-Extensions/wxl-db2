// SPDX-License-Identifier: GPL-3.0-or-later
// ChrRaces joined to the retail chrraces.db2 the archives hold: the client's rows as it loads them, then a row for
// each retail id of 32 or less the client lacks (a race the data adds, the Kul Tirans' 32), made a 3.3.5 row.
//
// The client sizes its character variations by ChrRaces' largest id (CCharacterComponent::Initialize 0x004F1A20 from
// CVar::RegisterCharacterComponent, WowClientInit 0x0040417C), after the static tables load (ClientDBInitialize
// 0x0040414B, StaticDBLoadAll 0x006337D0): a row added here is in the table before. Never past 32: the client keeps
// races in 32-bit masks (1 << (race - 1)).

#pragma once

#include "tables/NativeTable.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// The highest race id a row is added for.
    constexpr int32_t kLastRace = 32;

    /// Whether retail races are added (RetailRaces); on by default.
    void SetRetailRaces(bool on);

    /// The client's ChrRaces just loaded from its file (`db` its WowClientDB<ChrRacesRec>, `stringBytes` its string
    /// block's size): the retail rows of the ids it lacks, up to kLastRace, joined after its own.
    void JoinRaceTable(void* db, const char* file, int32_t line, uint32_t stringBytes);

    /// The join's report (rows added, the table's outcome).
    const Report& RaceTableReport();

    /// Where the join's lines go; none by default.
    void SetRaceLog(LogFn log);
}
