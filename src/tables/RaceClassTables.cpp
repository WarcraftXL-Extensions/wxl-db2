// SPDX-License-Identifier: GPL-3.0-or-later
// CharBaseInfo joined to the retail charbaseinfo.db2: the classes of the races the client's file has no retail pair for.

#include "tables/RaceClassTables.hpp"

#include "gen/Types.gen.hpp"
#include "table/Db2Table.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace wxl_db2::tables
{
    namespace
    {
        namespace off = wxl::offsets;

        // charbaseinfo.db2 12.1.7 (WoWDBDefs CharBaseInfo.dbd, layout FEC46FB7): every physical field in file order,
        // the id not inline.
        constexpr Field kCharBaseInfoFields[] = {
            { "RaceID" }, { "ClassID" }, { "OtherFactionRaceID" },
        };
        constexpr Definition kCharBaseInfo{
            "charbaseinfo", "DBFilesClient\\charbaseinfo.db2", 0xFEC46FB7u, kCharBaseInfoFields,
        };

        const TableBinding kBinding = {
            "CharBaseInfo", "DBFilesClient\\charbaseinfo.db2", 0xFEC46FB7u, sizeof(CharBaseInfoRec), {}, {}, {}, {},
            offsetof(CharBaseInfoRec, m_generatedID), false,
        };

        /// A client table as every WowClientDB<T> lays it out: the common part, the IDatabase vtable, then the records
        /// and their index by id (+0x1C, +0x20).
        struct ClientDb : gen::WowClientDB_Base
        {
            void* m_database;       // 0x18
            uint8_t* m_records;     // 0x1C
            uint8_t** m_recordsById; // 0x20
        };
        static_assert(offsetof(ClientDb, m_records) == 0x1C);

        Report g_report;
        RaceClassJoin g_join;
        bool g_on = true;
        LogFn g_log = nullptr;

        void Log(bool warning, const std::string& text)
        {
            if (g_log)
                g_log(warning, text.c_str());
        }

        bool Holds(const ClientDb& d, int32_t id)
        {
            return d.m_loaded && d.m_recordsById && id >= d.m_minID && id <= d.m_maxID && d.m_recordsById[id - d.m_minID];
        }

        ClientTable View(ClientDb& d)
        {
            return {&d.m_loaded, &d.m_numRecords, &d.m_maxID, &d.m_minID, &d.m_strings,
                    reinterpret_cast<void**>(&d.m_records), reinterpret_cast<void***>(&d.m_recordsById)};
        }

        /// "9 (1 3 4), 37 (1 3)".
        std::string List(const std::map<uint32_t, std::set<uint32_t>>& byRace)
        {
            std::string text;
            for (const auto& [race, classes] : byRace)
            {
                text += (text.empty() ? "" : ", ") + std::to_string(race) + " (";
                bool first = true;
                for (const uint32_t c : classes)
                    text += (first ? "" : " ") + std::to_string(c), first = false;
                text += ")";
            }
            return text;
        }
    }

    void SetRetailRaceClasses(bool on) { g_on = on; }

    void SetRaceClassLog(LogFn log) { g_log = log; }

    const RaceClassJoin& RaceClassJoinResult() { return g_join; }

    const Report& RaceClassTableReport() { return g_report; }

    void JoinRaceClassTable(void* charBaseInfo, const void* chrRaces, const void* chrClasses, const char* file, int32_t line)
    {
        g_join = RaceClassJoin{};
        g_report = Report{};
        if (!g_on)
        {
            Log(false, "race classes: retail race classes off (RetailRaceClasses): the client's own CharBaseInfo");
            return;
        }
        auto& base = *static_cast<ClientDb*>(charBaseInfo);
        const auto& races = *static_cast<const ClientDb*>(chrRaces);
        const auto& classes = *static_cast<const ClientDb*>(chrClasses);
        // The three load in this order (StaticDBLoadAll 0x006337D0: CharBaseInfo, ChrClasses, ChrRaces); one the client
        // left out (its file of no row) is left alone.
        if (!base.m_loaded || !races.m_loaded || !classes.m_loaded)
        {
            Log(false, "race classes: CharBaseInfo, ChrClasses or ChrRaces not loaded: the client's own CharBaseInfo");
            return;
        }
        Table retail;
        std::string error;
        if (!retail.Load(kCharBaseInfo, &error))
        {
            Log(false, "race classes: no retail charbaseinfo.db2 (" + error + "): the client's own CharBaseInfo");
            return;
        }

        // The client's pairs, and retail's. A race the client's file gives a class retail gives it too is held: its
        // classes stay the client's. A pair retail lacks (a class of the data's own, past retail's classes) holds no
        // race: the race still takes its retail classes, beside that pair.
        std::set<std::pair<uint32_t, uint32_t>> filePairs, retailPairs;
        for (int32_t i = 0; i < base.m_numRecords; ++i)
        {
            const uint8_t* rec = base.m_records + size_t(i) * sizeof(CharBaseInfoRec);
            filePairs.insert({rec[0], rec[1]});
        }
        for (const wdc5::Row& row : retail.Rows())
            retailPairs.insert({retail.Value(row, "RaceID"), retail.Value(row, "ClassID")});
        std::set<uint32_t> held;
        std::map<uint32_t, std::set<uint32_t>> own;
        for (const auto& [race, cls] : filePairs)
        {
            if (retailPairs.count({race, cls}))
                held.insert(race);
        }
        for (const auto& [race, cls] : filePairs)
        {
            if (!held.count(race))
                own[race].insert(cls);
        }

        std::map<uint32_t, std::set<uint32_t>> add, unknown;
        std::set<uint32_t> heldRetail, noRace;
        for (const wdc5::Row& row : retail.Rows())
        {
            const uint32_t race = retail.Value(row, "RaceID"), cls = retail.Value(row, "ClassID");
            if (race < 1 || race > 255 || cls < 1 || cls > 255 || filePairs.count({race, cls}))
                continue;
            if (held.count(race))
                heldRetail.insert(race);
            else if (!Holds(races, int32_t(race)))
                noRace.insert(race);
            else if (!Holds(classes, int32_t(cls)))
                unknown[race].insert(cls);
            else
                add[race].insert(cls);
        }
        g_join.races = uint32_t(add.size());
        g_join.heldRaces = uint32_t(heldRetail.size());
        g_join.noRace = uint32_t(noRace.size());
        for (const auto& [race, list] : unknown)
            g_join.unknownClass += uint32_t(list.size());

        std::vector<CharBaseInfoRec> rows;
        int32_t next = base.m_numRecords > 0 ? base.m_maxID + 1 : 0;
        for (const auto& [race, list] : add)
            for (const uint32_t cls : list)
                rows.push_back({uint8_t(race), uint8_t(cls), {0, 0}, next++});
        g_join.added = uint32_t(rows.size());

        if (!rows.empty())
        {
            auto* p = static_cast<uint8_t*>(wxl::game::Native<off::SMemAllocFn>(off::SMemAlloc)(sizeof(CharBaseInfoRec) * rows.size(),
                                                                                              file, line, 0));
            if (!p)
            {
                g_join = RaceClassJoin{};
                Log(true, "race classes: no memory for the retail rows: the client's own CharBaseInfo");
                return;
            }
            std::memcpy(p, rows.data(), sizeof(CharBaseInfoRec) * rows.size());
            // No text field: the client's string block (one byte) is replaced by an empty one.
            if (JoinRows(kBinding, View(base), 0, p, uint32_t(rows.size()), file, line, g_report) != Outcome::Loaded)
            {
                g_join = RaceClassJoin{};
                Log(true, std::string("race classes: ") + g_report.why);
                return;
            }
        }

        std::string none;
        for (const uint32_t race : noRace)
            none += (none.empty() ? "" : " ") + std::to_string(race);
        Log(false, "race classes: " + std::to_string(rows.size()) + " retail row(s) added to CharBaseInfo" +
                       (add.empty() ? "" : ": " + List(add)) + "; " + std::to_string(heldRetail.size()) +
                       " race(s) the client's file gives a class to kept as it loads them" +
                       (own.empty() ? "" : "; races the client's file names only with classes retail lacks, given "
                                           "their retail classes beside them: " + List(own)) +
                       (unknown.empty() ? "" : "; classes ChrClasses lacks left out (the creation screen reads a class's "
                                               "row without a test): " + List(unknown)) +
                       (none.empty() ? "" : "; races ChrRaces lacks left out: " + none) + " (RetailRaceClasses)");
    }
}
