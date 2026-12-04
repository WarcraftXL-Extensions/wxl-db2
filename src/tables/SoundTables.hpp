// SPDX-License-Identifier: GPL-3.0-or-later
// The client's sound tables (ZoneMusic, SoundAmbience, ZoneIntroMusicTable, TerrainType, TerrainTypeSounds,
// FootstepTerrainLookup) joined to the retail DB2 files when the archives hold them: the client's own rows kept, the
// retail rows of the ids its files lack added, their ids as Blizzard numbers them.

#pragma once

#include "tables/NativeTable.hpp"
#include "tables/SoundRecords.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// The tables, in the order of Reports().
    enum class SoundTable : uint8_t
    {
        ZoneMusic,
        SoundAmbience,
        ZoneIntroMusicTable,
        TerrainType,
        TerrainTypeSounds,
        FootstepTerrainLookup,
        Count,
    };

    /// The whole replaced load of a table (`db` the client's WowClientDB<T>): the client's .dbc as the client reads it
    /// and the DB2's other ids, or the DB2 alone when the archives hold no .dbc.
    void LoadSoundTable(SoundTable table, void* db, const char* file, int32_t line);

    /// After a native load: the DB2's rows of the ids the file lacks (stringBytes: the file's string block).
    void AddSoundTable(SoundTable table, void* db, const char* file, int32_t line, uint32_t stringBytes);
    /// Without a .dbc: the DB2 alone; false when the archives hold none or it does not decode.
    bool LoadSoundTableAlone(SoundTable table, void* db, const char* file, int32_t line);

    /// The last load of each table.
    const Report& SoundTableReport(SoundTable table);
    const char* SoundTableName(SoundTable table);

    /// What keeping the footstep caches in bounds did.
    struct FootstepCheck
    {
        int32_t soundSlots = 0;      // TerrainTypeSounds' largest id + 1: the slots of each footstep cache
        uint32_t typesHidden = 0;    // TerrainType rows whose sound lies past the slots: out of the index
        uint32_t lookupsLeftOut = 0; // FootstepTerrainLookup rows whose terrain sound lies past them: marked -1
    };

    /// The client sizes each footstep cache by TerrainTypeSounds' largest id + 1 (SI2::InitFootstepSounds, Wow.exe
    /// 0x004CF990), writes FootstepTerrainLookup's terrain sound as an index into it (skipping only a negative one) and
    /// reads TerrainType's sound as one (GetFootstepSound, 0x004CF100), with no bound. A TerrainType row past the slots
    /// leaves the index (GetRecord answers none: the client falls back to terrain 0, as for any unknown terrain); a
    /// lookup row past them takes -1 (the client skips it). Rows in bounds are untouched.
    FootstepCheck KeepFootstepsInBounds(client::WowClientDB_Sound<client::TerrainTypeRec>& types,
                                        const client::WowClientDB_Sound<client::TerrainTypeSoundsRec>& sounds,
                                        client::WowClientDB_Sound<client::FootstepTerrainLookupRec>& lookups);

    /// Runs the check on the client's three tables once all three are loaded (each load calls it).
    void CheckClientFootsteps();
    /// Where the check's one line goes (a warning when it left rows out); none by default.
    void SetFootstepLog(LogFn log);
}
