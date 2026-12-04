// SPDX-License-Identifier: GPL-3.0-or-later
// ParticleColor beside Wow.exe's own code (the stock image), on real files:
//  - the replaced load gives Wow.exe's own table from the client's .dbc alone (WXL_PARTICLE_COLOR_DBC: a folder with the
//    client's ParticleColor.dbc) when the data holds no retail table, and when RetailParticleColors is off;
//  - beside the retail table (WXL_PARTICLE_COLOR_DIR: a folder with particlecolor.db2) every retail row is in the
//    client's table, replacing the client's row of its id (292, 309 and 585 take other colours; 281 keeps the same),
//    the ids only retail holds added (1143, the colours of Norushen's short blade), one index over them all;
//  - the retail rows as the decoder reads them hold the client's ten values for 103 of its 106 rows (field order).
// Skipped (77) without the folders.

#include "LiquidFixture.hpp"
#include "catalog/gen/ParticleColor.gen.hpp"
#include "tables/ParticleColorTables.hpp"

#include "wxl/offsets/WowClientDB.hpp"
#include "wxl/offsets/WowClientDB_Common.hpp"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace test
{
    template <>
    inline bool IsString<wxl_db2::client::ParticleColorRec>(size_t) { return false; }
}

namespace
{
    using namespace test;
    using wxl_db2::client::ParticleColorRec;
    namespace tables = wxl_db2::tables;

    using T = test::Table<wxl_db2::client::WowClientDB_ParticleColor>;
    constexpr const char* kDbc = "dbfilesclient\\particlecolor.dbc";
    constexpr const char* kDb2 = "dbfilesclient\\particlecolor.db2";

    std::unique_ptr<T> New() { return std::make_unique<T>(off::WowClientDB_ParticleColorRec::LoadRecords); }

    void WowLoad(T& t)
    {
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(off::WowClientDB_Common_ParticleColorRec::Load)(
            &t.db, nullptr, "test", 1);
    }

    void NativeLoad(T& t) { wxl_db2::native::WowClientDB_Common_ParticleColorRec_Load(&t.db, nullptr, "test", 1); }

    const ParticleColorRec* Rec(const T& t, int32_t id)
    {
        const auto& d = t.db;
        return d.m_recordsById && id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
    }

    bool Equal(const ParticleColorRec* a, const ParticleColorRec* b)
    {
        return a && b && std::memcmp(a, b, sizeof *a) == 0;
    }

    std::vector<uint8_t> ReadFile(const std::filesystem::path& p)
    {
        std::ifstream in(p, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::vector<uint8_t> FileIn(const char* dir, const std::string& name)
    {
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (Lower(e.path().filename().string()) == name)
                return ReadFile(e.path());
        return {};
    }

    void Log(bool warning, const char* text) { std::printf("     log%s: %s\n", warning ? " (warning)" : "", text); }

    void Run(const std::vector<uint8_t>& dbc, const std::vector<uint8_t>& db2)
    {
        tables::SetParticleColorLog(&Log);
        files::g_files.clear();
        files::g_files[kDbc] = dbc;

        // The .dbc alone: Wow.exe's table.
        auto wow = New();
        WowLoad(*wow);
        tables::SetRetailParticleColors(true);
        auto alone = New();
        NativeLoad(*alone);
        std::string why;
        Check(wow->db.m_numRecords == 106 && Same(*wow, *alone, DbcStrings(dbc), why),
              ("without the retail table the .dbc loads as Wow.exe loads it " + why).c_str());

        // The retail table in the data, the setting off: Wow.exe's table.
        files::g_files[kDb2] = db2;
        tables::SetRetailParticleColors(false);
        auto disabled = New();
        NativeLoad(*disabled);
        why.clear();
        Check(Same(*wow, *disabled, DbcStrings(dbc), why), ("RetailParticleColors off: Wow.exe's table " + why).c_str());

        // The retail rows as the decoder reads them.
        wxl_db2::Table retail;
        std::string error;
        std::vector<ParticleColorRec> built;
        if (retail.LoadBytes(wxl_db2::catalog::kParticleColorDefinition, db2.data(), db2.size(), &error))
            tables::BuildParticleColors(retail, built);
        Check(built.size() == 2121 && built.front().m_id == 281 && built.back().m_id == 2776,
              ("the retail table: 2 121 rows (copies included), ids 281..2776 " + error).c_str());
        uint32_t same = 0, other = 0;
        for (const ParticleColorRec& c : built)
            if (const ParticleColorRec* own = Rec(*wow, c.m_id))
                ++(Equal(own, &c) ? same : other);
        Check(same == 103 && other == 3, "103 of the client's 106 rows hold the retail values, 3 do not (field order)");

        // Joined.
        tables::SetRetailParticleColors(true);
        auto joined = New();
        NativeLoad(*joined);
        const tables::Report& r = tables::ParticleColorTableReport();
        Check(r.outcome == tables::Outcome::Loaded && r.replacedRows == 106 && r.stockRows == 0 &&
                  joined->db.m_numRecords == 2121 && joined->db.m_minID == 281 && joined->db.m_maxID == 2776,
              "joined: the 2 121 retail rows, the client's 106 replaced by the retail rows of their ids");
        bool all = true;
        for (const ParticleColorRec& c : built)
            all = all && Equal(Rec(*joined, c.m_id), &c);
        Check(all, "joined: every id finds its retail row through the client's index");
        Check(!Equal(Rec(*wow, 292), Rec(*joined, 292)) && !Equal(Rec(*wow, 309), Rec(*joined, 309)) &&
                  !Equal(Rec(*wow, 585), Rec(*joined, 585)),
              "joined: 292, 309 and 585 take the retail colours");
        Check(Equal(Rec(*wow, 281), Rec(*joined, 281)), "joined: 281 holds the same colours as the client's row");
        const ParticleColorRec* n = Rec(*joined, 1143);
        Check(!Rec(*wow, 1143) && n && n->m_start[0] == 4280176700u && n->m_mid[0] == 4281117899u &&
                  n->m_end[2] == 4284137100u,
              "joined: 1143 (only retail holds it) added with its colours");
        if (n)
            std::printf("     1143: start %08X %08X %08X, mid %08X %08X %08X, end %08X %08X %08X\n", n->m_start[0],
                        n->m_start[1], n->m_start[2], n->m_mid[0], n->m_mid[1], n->m_mid[2], n->m_end[0], n->m_end[1],
                        n->m_end[2]);

        // No client file: the retail rows alone.
        files::g_files.erase(kDbc);
        auto only = New();
        NativeLoad(*only);
        Check(only->db.m_loaded && only->db.m_numRecords == 2121 && Equal(Rec(*only, 1143), n),
              "without the client's file: the retail rows alone");
        files::g_files.clear();
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dbcDir = std::getenv("WXL_PARTICLE_COLOR_DBC");
    const char* db2Dir = std::getenv("WXL_PARTICLE_COLOR_DIR");
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    const std::vector<uint8_t> dbc = dbcDir && *dbcDir ? FileIn(dbcDir, "particlecolor.dbc") : std::vector<uint8_t>{};
    const std::vector<uint8_t> db2 = db2Dir && *db2Dir ? FileIn(db2Dir, "particlecolor.db2") : std::vector<uint8_t>{};
    if (dbc.empty() || db2.empty())
    {
        std::printf("skipped: set WXL_PARTICLE_COLOR_DBC (a folder with ParticleColor.dbc) and WXL_PARTICLE_COLOR_DIR "
                    "(a folder with particlecolor.db2)\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    Run(dbc, db2);
    return wxl::stock::Result();
}
