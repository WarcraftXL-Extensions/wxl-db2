// SPDX-License-Identifier: GPL-3.0-or-later
// ChrRaces joined to the retail chrraces.db2 the archives hold: the client's rows as it loads them, then a row for
// each retail race the client lacks (a race the data adds, the Kul Tirans' 32, the Mechagnomes' 37), made a 3.3.5 row.
//
// The client sizes its character variations by ChrRaces' largest id (CCharacterComponent::Initialize 0x004F1A20 from
// CVar::RegisterCharacterComponent, WowClientInit 0x0040417C), after the static tables load (ClientDBInitialize
// 0x0040414B, StaticDBLoadAll 0x006337D0): a row added here is in the table before.
//
// The client keeps races in 32-bit masks, `1 << (race - 1)`, made inline wherever it tests one: a race past 32 folds
// onto a low race's bit (37 onto 4). Retail names each race's bit, ChrRaces.PlayableRaceBit (race - 1 up to 32, a free
// bit of the 32 for the allied races past it: the Mechagnomes' 14). A race past 32 is added only with such a bit
// (RetailRacesPast32); the client's masks read it only where an extension makes them (this one does not): without one,
// a unit of that race answers a mask as the race its id folds onto.
//
// An added race is a race no player takes (ChrRaces flag 0x1): the creation screen lists every row without that flag
// whose faction template is the Alliance's or the Horde's, on a screen that has a button per race of the client's own.

#pragma once

#include "tables/NativeTable.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// The highest race id whose bit `1 << (race - 1)` is its own in a 32-bit mask: past it, PlayableRaceBit decides.
    constexpr int32_t kLastRace = 32;
    /// The highest race id at all: a race is a byte wherever the client carries one (UNIT_FIELD_BYTES_0).
    constexpr int32_t kLastRaceByte = 255;

    /// Whether retail races are added (RetailRaces), and those past kLastRace with a bit of a 32-bit mask
    /// (RetailRacesPast32); both on by default.
    void SetRetailRaces(bool on, bool past32 = true);

    /// The client's ChrRaces just loaded from its file (`db` its WowClientDB<ChrRacesRec>, `stringBytes` its string
    /// block's size): the retail rows of the ids it lacks, joined after its own, each flagged a race no player takes.
    void JoinRaceTable(void* db, const char* file, int32_t line, uint32_t stringBytes);

    /// The join's report (rows added, the table's outcome).
    const Report& RaceTableReport();

    /// Where the join's lines go; none by default.
    void SetRaceLog(LogFn log);
}
