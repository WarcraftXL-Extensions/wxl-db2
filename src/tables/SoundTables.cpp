// SPDX-License-Identifier: GPL-3.0-or-later
// The sound tables' bindings applied to the client's own table objects, and the footstep caches kept in bounds.

#include "tables/SoundTables.hpp"

#include "tables/gen/FootstepTerrainLookupBinding.gen.hpp"
#include "tables/gen/SoundAmbienceBinding.gen.hpp"
#include "tables/gen/TerrainTypeBinding.gen.hpp"
#include "tables/gen/TerrainTypeSoundsBinding.gen.hpp"
#include "tables/gen/ZoneIntroMusicTableBinding.gen.hpp"
#include "tables/gen/ZoneMusicBinding.gen.hpp"

#include "wxl/offsets/free/G.hpp"

#include <cstdio>

namespace wxl_db2::tables
{
    namespace
    {
        static_assert(sizeof(client::ZoneMusicRec) == bindings::kZoneMusic.recordSize);
        static_assert(sizeof(client::SoundAmbienceRec) == bindings::kSoundAmbience.recordSize);
        static_assert(sizeof(client::ZoneIntroMusicTableRec) == bindings::kZoneIntroMusicTable.recordSize);
        static_assert(sizeof(client::TerrainTypeRec) == bindings::kTerrainType.recordSize);
        static_assert(sizeof(client::TerrainTypeSoundsRec) == bindings::kTerrainTypeSounds.recordSize);
        static_assert(sizeof(client::FootstepTerrainLookupRec) == bindings::kFootstepTerrainLookup.recordSize);

        constexpr size_t kCount = static_cast<size_t>(SoundTable::Count);
        const TableBinding* const kBindings[kCount] = {
            &bindings::kZoneMusic,   &bindings::kSoundAmbience,     &bindings::kZoneIntroMusicTable,
            &bindings::kTerrainType, &bindings::kTerrainTypeSounds, &bindings::kFootstepTerrainLookup,
        };
        Report g_reports[kCount];

        ClientTable View(void* db)
        {
            // Every WowClientDB<T> has one layout (SoundRecords.hpp): any record type gives the same view.
            auto* d = static_cast<client::WowClientDB_Sound<client::TerrainTypeSoundsRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        size_t Index(SoundTable t) { return static_cast<size_t>(t); }
    }

    bool LoadSoundTableAlone(SoundTable table, void* db, const char* file, int32_t line)
    {
        return LoadNative(*kBindings[Index(table)], View(db), file, line, g_reports[Index(table)]) == Outcome::Loaded;
    }

    void AddSoundTable(SoundTable table, void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        AddNative(*kBindings[Index(table)], View(db), stringBytes, file, line, g_reports[Index(table)]);
    }

    const Report& SoundTableReport(SoundTable table) { return g_reports[Index(table)]; }

    const char* SoundTableName(SoundTable table) { return kBindings[Index(table)]->table; }

    FootstepCheck KeepFootstepsInBounds(client::WowClientDB_Sound<client::TerrainTypeRec>& types,
                                        const client::WowClientDB_Sound<client::TerrainTypeSoundsRec>& sounds,
                                        client::WowClientDB_Sound<client::FootstepTerrainLookupRec>& lookups)
    {
        FootstepCheck check;
        // InitFootstepSounds: count = g_terrainTypeSoundsDB.m_maxID + 1, whether the table loaded or not.
        check.soundSlots = sounds.m_maxID + 1 > 0 ? sounds.m_maxID + 1 : 0;
        const auto outside = [&](int32_t slot) { return slot < 0 || slot >= check.soundSlots; };
        if (types.m_loaded && types.m_recordsById)
            for (int32_t i = 0; i <= types.m_maxID - types.m_minID; ++i)
                if (client::TerrainTypeRec* rec = types.m_recordsById[i]; rec && outside(rec->m_soundID))
                {
                    types.m_recordsById[i] = nullptr;
                    ++check.typesHidden;
                }
        if (lookups.m_loaded && lookups.m_records)
            for (int32_t r = 0; r < lookups.m_numRecords; ++r)
            {
                client::FootstepTerrainLookupRec& rec = lookups.m_records[r];
                // A negative terrain sound is already skipped by the client.
                if (rec.m_terrainSoundID >= 0 && outside(rec.m_terrainSoundID))
                {
                    rec.m_terrainSoundID = -1;
                    ++check.lookupsLeftOut;
                }
            }
        return check;
    }

    namespace
    {
        LogFn g_footstepLog = nullptr;
    }

    void CheckClientFootsteps()
    {
        namespace off = wxl::offsets;
        auto* types = reinterpret_cast<client::WowClientDB_Sound<client::TerrainTypeRec>*>(off::g_terrainTypeDB);
        auto* sounds = reinterpret_cast<client::WowClientDB_Sound<client::TerrainTypeSoundsRec>*>(off::g_terrainTypeSoundsDB);
        auto* lookups = reinterpret_cast<client::WowClientDB_Sound<client::FootstepTerrainLookupRec>*>(off::g_footstepTerrainLookupDB);
        static bool s_done = false;
        if (s_done || !types->m_loaded || !sounds->m_loaded || !lookups->m_loaded)
            return;
        s_done = true;
        const FootstepCheck c = KeepFootstepsInBounds(*types, *sounds, *lookups);
        char text[256];
        std::snprintf(text, sizeof text, "footsteps: %d terrain sound slots; %u TerrainType rows past them left out of "
                      "the index, %u FootstepTerrainLookup rows past them skipped", c.soundSlots, c.typesHidden,
                      c.lookupsLeftOut);
        if (g_footstepLog)
            g_footstepLog(c.typesHidden || c.lookupsLeftOut, text);
    }

    void SetFootstepLog(LogFn log) { g_footstepLog = log; }
}
