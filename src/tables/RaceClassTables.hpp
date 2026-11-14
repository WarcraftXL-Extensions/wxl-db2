// SPDX-License-Identifier: GPL-3.0-or-later
// CharBaseInfo (which class a race may be) joined to the retail charbaseinfo.db2 the archives hold: the client's rows
// as it loads them, then the retail rows of each race ChrRaces holds and the client's file gives no class retail gives
// it too. A file row of a class retail does not have for that race (a class past retail's own) holds no race: the race
// keeps it and takes its retail classes beside it.
//
// The client reads the table in three places (Wow.exe 12340):
//  - CCharacterCreation::CalcClasses 0x004E1ED0 keeps, for the race picked on the creation screen, the ChrClasses row
//    of each of its classes, a NULL one for a class ChrClasses lacks, which CCharacterCreation::IsClassValidForRace
//    0x004E01B0 then dereferences: a row of a class the client does not know ends the game on that screen. A retail
//    row of such a class (Monk 10, Demon Hunter 12, Evoker 13...) is left out;
//  - IsValidRaceClassCombo 0x004DFFE0 (Script_IsRaceClassValid 0x004E0D00, CCharacterCreation::SetSelectedRace);
//  - BuildSkillLineLinkInfoTable 0x00812030, in the world: SpellTableLookupAbility 0x00812410 answers for the
//    player's own race and class from a table built once from CharBaseInfo's rows, and from nothing else. Without a
//    row of its race and class, a player has no skill line for any of its spells (ranks, trade skills, weapon and
//    defense skills, languages).
//
// A row here does not make a race a player's: the creation screen lists a race by its ChrRaces row (flag 0x1 unset,
// a faction template of the Alliance or the Horde), and an added race holds that flag (tables/RaceTables.hpp).
//
// The record in memory (WowClientDB<CharBaseInfoRec>::LoadRecords 0x00659B80, CharBaseInfoRec::Read 0x008AADB0): 8
// bytes, the race and the class a byte each, then the row's number as its id (the file has none).

#pragma once

#include "tables/NativeTable.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// The client's CharBaseInfo record.
    struct CharBaseInfoRec
    {
        uint8_t m_raceID;      // 0x0
        uint8_t m_classID;     // 0x1
        uint8_t m_unused[2];   // 0x2
        int32_t m_generatedID; // 0x4: the row's number
    };
    static_assert(sizeof(CharBaseInfoRec) == 8);

    /// What the join did, beside its Report.
    struct RaceClassJoin
    {
        uint32_t races = 0;        // races given their retail rows
        uint32_t added = 0;        // rows added
        uint32_t unknownClass = 0; // retail rows left out: ChrClasses holds no such class
        uint32_t heldRaces = 0;    // retail races left as the client's file holds them
        uint32_t noRace = 0;       // retail races left out: ChrRaces holds no such race
    };

    /// Whether the retail rows are added (RetailRaceClasses); on by default.
    void SetRetailRaceClasses(bool on);

    /// `charBaseInfo`, `chrRaces` and `chrClasses`: the client's WowClientDB<T> of each, ChrRaces already joined to
    /// its retail races. CharBaseInfo takes the retail rows of the races ChrRaces holds and its own file names with no
    /// pair retail has, less those of a class ChrClasses lacks and those the file already holds. A table the client has
    /// not loaded stays as it is.
    void JoinRaceClassTable(void* charBaseInfo, const void* chrRaces, const void* chrClasses, const char* file, int32_t line);

    /// The last join's counts and report.
    const RaceClassJoin& RaceClassJoinResult();
    const Report& RaceClassTableReport();

    /// Where the join's line goes; none by default.
    void SetRaceClassLog(LogFn log);
}
