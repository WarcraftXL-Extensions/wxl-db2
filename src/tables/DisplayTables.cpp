// SPDX-License-Identifier: GPL-3.0-or-later
// The display tables' bindings applied to the client's own table objects, and the added rows kept usable.

#include "tables/DisplayTables.hpp"

#include "tables/gen/CreatureDisplayInfoBinding.gen.hpp"
#include "tables/gen/CreatureDisplayInfoExtraBinding.gen.hpp"
#include "tables/gen/CreatureModelDataBinding.gen.hpp"
#include "tables/gen/EmotesBinding.gen.hpp"
#include "tables/gen/GameObjectDisplayInfoBinding.gen.hpp"

#include "wxl/offsets/free/G.hpp"

#include <cstdio>

namespace wxl_db2::tables
{
    namespace
    {
        static_assert(sizeof(client::CreatureDisplayInfoRec) == bindings::kCreatureDisplayInfo.recordSize);
        static_assert(sizeof(client::CreatureDisplayInfoExtraRec) == bindings::kCreatureDisplayInfoExtra.recordSize);
        static_assert(sizeof(client::CreatureModelDataRec) == bindings::kCreatureModelData.recordSize);
        static_assert(sizeof(client::GameObjectDisplayInfoRec) == bindings::kGameObjectDisplayInfo.recordSize);
        static_assert(sizeof(client::EmotesRec) == bindings::kEmotes.recordSize);

        constexpr size_t kCount = static_cast<size_t>(DisplayTable::Count);
        const TableBinding* const kBindings[kCount] = {
            &bindings::kCreatureDisplayInfo,   &bindings::kCreatureDisplayInfoExtra, &bindings::kCreatureModelData,
            &bindings::kGameObjectDisplayInfo, &bindings::kEmotes,
        };
        Report g_reports[kCount];

        ClientTable View(void* db)
        {
            // Every WowClientDB<T> has one layout (DisplayRecords.hpp): any record type gives the same view.
            auto* d = static_cast<client::WowClientDB_Display<client::EmotesRec>*>(db);
            return {&d->m_loaded, &d->m_numRecords, &d->m_maxID, &d->m_minID, &d->m_strings,
                    reinterpret_cast<void**>(&d->m_records), reinterpret_cast<void***>(&d->m_recordsById)};
        }

        size_t Index(DisplayTable t) { return static_cast<size_t>(t); }

        template <class T>
        T* Find(const client::WowClientDB_Display<T>& db, int32_t id)
        {
            if (!db.m_loaded || !db.m_recordsById || id < db.m_minID || id > db.m_maxID)
                return nullptr;
            return db.m_recordsById[id - db.m_minID];
        }

        template <class T>
        void Hide(client::WowClientDB_Display<T>& db, int32_t id)
        {
            if (Find(db, id))
                db.m_recordsById[id - db.m_minID] = nullptr;
        }

        LogFn g_displayLog = nullptr;
        bool g_retailDisplayOverrides = false;
    }

    bool LoadDisplayTableAlone(DisplayTable table, void* db, const char* file, int32_t line)
    {
        return LoadNative(*kBindings[Index(table)], View(db), file, line, g_reports[Index(table)]) == Outcome::Loaded;
    }

    void AddDisplayTable(DisplayTable table, void* db, const char* file, int32_t line, uint32_t stringBytes)
    {
        TableBinding binding = *kBindings[Index(table)];
        if (g_retailDisplayOverrides &&
            (table == DisplayTable::CreatureDisplayInfo || table == DisplayTable::CreatureModelData))
            binding.retailWins = true;
        AddNative(binding, View(db), stringBytes, file, line, g_reports[Index(table)]);
    }

    const Report& DisplayTableReport(DisplayTable table) { return g_reports[Index(table)]; }

    const char* DisplayTableName(DisplayTable table) { return kBindings[Index(table)]->table; }

    DisplayCheck KeepDisplaysUsable(client::WowClientDB_Display<client::CreatureDisplayInfoRec>& displays, int32_t addedDisplays,
                                    client::WowClientDB_Display<client::CreatureDisplayInfoExtraRec>& extras, int32_t addedExtras,
                                    const client::WowClientDB_Display<client::CreatureModelDataRec>& models,
                                    const client::WowClientDB_Base& races, void* const* racesById)
    {
        DisplayCheck check;
        const auto hasRace = [&](int32_t race) {
            return races.m_loaded && racesById && race >= races.m_minID && race <= races.m_maxID &&
                   racesById[race - races.m_minID] != nullptr;
        };
        if (extras.m_loaded && extras.m_records)
            for (int32_t r = addedExtras; r < extras.m_numRecords; ++r)
            {
                const client::CreatureDisplayInfoExtraRec& rec = extras.m_records[r];
                // Only the row the index answers for its id (a later row of a repeated id wins).
                if (Find(extras, rec.m_id) == &rec && !hasRace(rec.m_displayRaceID))
                {
                    Hide(extras, rec.m_id);
                    ++check.extrasHidden;
                }
            }
        if (displays.m_loaded && displays.m_records)
            for (int32_t r = addedDisplays; r < displays.m_numRecords; ++r)
            {
                client::CreatureDisplayInfoRec& rec = displays.m_records[r];
                if (Find(displays, rec.m_id) != &rec)
                    continue;
                if (!Find(models, rec.m_modelID))
                {
                    Hide(displays, rec.m_id);
                    ++check.displaysHidden;
                }
                else if (rec.m_extendedDisplayInfoID && !Find(extras, rec.m_extendedDisplayInfoID))
                {
                    rec.m_extendedDisplayInfoID = 0;
                    ++check.extrasCleared;
                }
            }
        return check;
    }

    void CheckClientDisplays()
    {
        namespace off = wxl::offsets;
        auto* displays = reinterpret_cast<client::WowClientDB_Display<client::CreatureDisplayInfoRec>*>(off::g_creatureDisplayInfoDB);
        auto* extras = reinterpret_cast<client::WowClientDB_Display<client::CreatureDisplayInfoExtraRec>*>(
            off::g_creatureDisplayInfoExtraDB);
        auto* models = reinterpret_cast<client::WowClientDB_Display<client::CreatureModelDataRec>*>(off::g_creatureModelDataDB);
        auto* races = reinterpret_cast<client::WowClientDB_Display<client::EmotesRec>*>(off::g_chrRacesDB);
        static bool s_done = false;
        if (s_done || !displays->m_loaded || !extras->m_loaded || !models->m_loaded)
            return;
        s_done = true;
        // The rows added to each table follow the client's own (NativeTable: one table, its rows then the added).
        const Report& d = g_reports[Index(DisplayTable::CreatureDisplayInfo)];
        const Report& x = g_reports[Index(DisplayTable::CreatureDisplayInfoExtra)];
        const int32_t addedDisplays = d.outcome == Outcome::Loaded ? static_cast<int32_t>(d.stockRows) : displays->m_numRecords;
        const int32_t addedExtras = x.outcome == Outcome::Loaded ? static_cast<int32_t>(x.stockRows) : extras->m_numRecords;
        const DisplayCheck c = KeepDisplaysUsable(*displays, addedDisplays, *extras, addedExtras, *models, *races,
                                                  reinterpret_cast<void* const*>(races->m_recordsById));
        char text[320];
        std::snprintf(text, sizeof text, "displays: %u added CreatureDisplayInfoExtra rows of a race ChrRaces lacks left out "
                      "of the index, %u added CreatureDisplayInfo rows whose model CreatureModelData lacks left out, %u "
                      "whose extra row is missing shown without one", c.extrasHidden, c.displaysHidden, c.extrasCleared);
        if (g_displayLog)
            g_displayLog(c.extrasHidden || c.displaysHidden || c.extrasCleared, text);
    }

    void SetDisplayLog(LogFn log) { g_displayLog = log; }
    void SetRetailDisplayOverrides(bool on) { g_retailDisplayOverrides = on; }
}
