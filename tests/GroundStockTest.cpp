// SPDX-License-Identifier: GPL-3.0-or-later
// The ground effect tables' replaced loads beside Wow.exe's own: the client's .dbc byte for byte, made-up DB2 files
// joined to it (the client's rows kept), the doodads' models named by FileDataID, and the memory each load keeps.

#include "GroundFixture.hpp"
#include "Wdc5Writer.hpp"
#include "names/PackNames.hpp"
#include "tables/gen/GroundEffectDoodadBinding.gen.hpp"
#include "tables/gen/GroundEffectTextureBinding.gen.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

namespace wxl_db2::gen
{
    void __fastcall WowClientDB_Common_GroundEffectTextureRec_Load(WowClientDB_Common_GroundEffectTextureRec*, void*, const char*, int32_t);
    void __fastcall WowClientDB_Common_GroundEffectDoodadRec_Load(WowClientDB_Common_GroundEffectDoodadRec*, void*, const char*, int32_t);
}

namespace
{
    using namespace test;
    namespace bindings = wxl_db2::bindings;
    namespace tables = wxl_db2::tables;
    using test::wdc5w::Row;

    constexpr const char* kTextureDbc = "dbfilesclient\\groundeffecttexture.dbc";
    constexpr const char* kDoodadDbc = "dbfilesclient\\groundeffectdoodad.dbc";
    constexpr const char* kTextureDb2 = "dbfilesclient\\groundeffecttexture.db2";
    constexpr const char* kDoodadDb2 = "dbfilesclient\\groundeffectdoodad.db2";

    void Baseline(TextureTable& t) { wxl_db2::gen::WowClientDB_Common_GroundEffectTextureRec_Load(&t.db, nullptr, "test", 1); }
    void Baseline(DoodadTable& t) { wxl_db2::gen::WowClientDB_Common_GroundEffectDoodadRec_Load(&t.db, nullptr, "test", 1); }

    /// A .dbc of 32-bit columns; `text` names the column holding a string (or -1).
    std::vector<uint8_t> Dbc(uint32_t columns, const std::vector<std::vector<uint32_t>>& rows, int text = -1,
                             const std::vector<std::string>& texts = {})
    {
        std::string strings(1, '\0');
        std::vector<uint8_t> out(20);
        for (size_t r = 0; r < rows.size(); ++r)
            for (uint32_t c = 0; c < columns; ++c)
            {
                uint32_t v = c < rows[r].size() ? rows[r][c] : 0;
                if (int(c) == text)
                    v = texts[r].empty() ? 0 : uint32_t(strings.size()), strings += texts[r], strings += '\0';
                out.insert(out.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4);
            }
        const uint32_t head[5] = {0x43424457, uint32_t(rows.size()), columns, columns * 4, uint32_t(strings.size())};
        std::memcpy(out.data(), head, sizeof head);
        out.insert(out.end(), strings.begin(), strings.end());
        return out;
    }

    std::vector<uint8_t> MadeUpTextureDbc()
    {
        return Dbc(11, {{327, 1, 2, 0, 0, 8, 4, 2, 2, 12, 3}, {400, 7, 0, 0, 0, 16, 0, 0, 0, 0, 1}, {350, 0, 0, 0, 0, 0, 0, 0, 0, 8, 2}});
    }

    std::vector<uint8_t> MadeUpDoodadDbc()
    {
        return Dbc(3, {{1, 0, 0}, {7, 0, 1}, {3, 0, 2}}, 1, {"ElwFlo01.mdl", "", "TanGra01.mdx"});
    }

    template <class T, class N, class G>
    void StockCase(const char* label, const std::vector<uint8_t>& dbc, const char* name, N newTable, G baseline)
    {
        files::g_files.clear();
        files::g_files[name] = dbc;
        std::unique_ptr<T> wow(newTable()), ours(newTable()), base(newTable());
        WowLoad(*wow);
        NativeLoad(*ours);
        baseline(*base);
        std::string why;
        const bool same = Same(*wow, *ours, DbcStrings(dbc), why);
        Check(same && wow->db.m_numRecords > 0, (std::string(label) + ": the replaced load gives Wow.exe's own table" + (same ? "" : " (" + why + ")")).c_str());
        Check(Same(*wow, *base, DbcStrings(dbc), why), (std::string(label) + ": the baseline gives Wow.exe's own table").c_str());
        std::printf("     %s: %d rows, ids %d-%d, kept %zu bytes (file %zu)\n", label, wow->db.m_numRecords, wow->db.m_minID,
                    wow->db.m_maxID, wow->Kept(DbcStrings(dbc)), dbc.size());
    }

    /// GroundEffectTexture: the client's three rows kept as it loads them, the DB2's other ids added (one of its
    /// rows holds an id the .dbc has), 16-bit doodads and signed 8-bit weights widened as the client's 32 bits.
    void TextureUnion()
    {
        files::g_files.clear();
        const auto dbc = MadeUpTextureDbc();
        files::g_files[kTextureDbc] = dbc;
        test::wdc5w::Section s;
        //            density sound  doodads[4]          weights[4]        splat[4]
        s.rows = {Row{327, {9, 5, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0}, {}},
                  Row{500, {24, 12, 4000, 4001, 0, 0, 10, 0xFF, 3, 4, 1, 2, 3, 4}, {}},
                  Row{220000, {0, 2, 65535, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0}, {}}};
        files::g_files[kTextureDb2] = test::wdc5w::Write(bindings::kGroundEffectTexture.layout, {1, 1, 4, 4, 4},
                                                         {32, 8, 16, 8, 8}, {s});
        std::unique_ptr<TextureTable> wow(NewTexture()), ours(NewTexture());
        WowLoad(*wow);
        files::ResetPeak();
        const size_t before = files::g_live;
        NativeLoad(*ours);
        const auto& r = tables::GroundEffectTextureReport();
        const auto& d = ours->db;
        std::string why;
        Check(r.outcome == tables::Outcome::Loaded && r.stockRows == 3 && r.addedRows == 2 && r.shadowedRows == 1,
              "union texture: the .dbc's 3 rows kept, 2 retail ids added, the retail row of id 327 left out");
        Check(SameStock(*wow, *ours, DbcStrings(dbc), why), ("union texture: the .dbc's ids as Wow.exe loads them " + why).c_str());
        const auto* a = Rec(d, 500);
        const auto* b = Rec(d, 220000);
        Check(a && a->m_density == 24 && a->m_sound == 12 && a->m_doodadID[0] == 4000 && a->m_doodadID[1] == 4001 &&
              a->m_doodadWeight[0] == 10 && a->m_doodadWeight[1] == -1 && a->m_doodadWeight[3] == 4,
              "union texture: density, sound, doodads and weights bound (a weight of 0xFF is -1, as a signed byte)");
        Check(b && b->m_doodadID[0] == 65535 && b->m_doodadWeight[0] == 16 && b->m_density == 0,
              "union texture: a 16-bit doodad id at its top, density 0 kept (the client reads it as 8)");
        Check(d.m_minID == 327 && d.m_maxID == 220000 && Rec(d, 327)->m_doodadID[0] == 1 && r.byIdBytes == 4u * (220000 - 327 + 1),
              "union texture: one index over ids 327-220000, id 327 the client's own row");
        Check(files::g_live - before == r.recordBytes + r.byIdBytes + r.stringBytes && files::g_peak - before == r.peakBytes,
              "union texture: one table kept, the peak as reported");
        std::printf("     union texture: kept %zu (records %zu + index %zu + strings %zu), peak %zu\n",
                    r.recordBytes + r.byIdBytes + r.stringBytes, r.recordBytes, r.byIdBytes, r.stringBytes, r.peakBytes);
    }

    /// GroundEffectDoodad from a made-up DB2 alone: each model's FileDataID named by the root listfile, relative to
    /// the client's folder when it lies in it, the whole name elsewhere, the fallback name when no pack names it.
    void DoodadNames()
    {
        files::g_files.clear();
        test::wdc5w::Section s;
        auto row = [](uint32_t id, uint32_t fdid, uint32_t flags) {
            return Row{id, {fdid, flags, 0x3F800000, 0x3F800000, 0, 0, 0, 0, 0}, {}};
        };
        s.rows = {row(1, 1001, 0), row(2, 1002, 1), row(3, 99999, 2), row(4, 0, 0), row(5, 1003, 0)};
        files::g_files[kDoodadDb2] = test::wdc5w::Write(bindings::kGroundEffectDoodad.layout,
                                                        std::vector<uint16_t>(9, 1), std::vector<uint8_t>(9, 32), {s});
        std::unique_ptr<DoodadTable> t(NewDoodad());
        NativeLoad(*t);
        const auto& r = tables::GroundEffectDoodadReport();
        const auto& d = t->db;
        auto path = [&](int32_t id) { return Rec(d, id) ? std::string(Rec(d, id)->m_doodadpath) : std::string("<none>"); };
        Check(r.outcome == tables::Outcome::Loaded && d.m_numRecords == 5 && r.unnamed == 1,
              "doodad names: 5 rows, one model id no listfile names");
        Check(path(1) == "Elwynn\\ElwGra01.m2", "doodad names: a model in World\\NoDXT\\Detail\\ written relative to it");
        Check(path(2) == "world\\expansion08\\doodads\\9pebble01.m2" && Rec(d, 2)->m_flags == 1,
              "doodad names: a model elsewhere keeps its whole name");
        Check(path(3) == "fdid\\99999.m2" && path(4).empty() && path(5) == "Tree01.m2",
              "doodad names: an unnamed model gets the fallback name, id 0 an empty path, any case of the folder");
        Check(Rec(d, 1)->m_doodadpath >= d.m_strings && Rec(d, 3)->m_doodadpath >= d.m_strings,
              "doodad names: every path in the table's one string block");
    }

    /// GroundEffectDoodad beside the client's .dbc: its paths kept at their offsets in the joined block.
    void DoodadUnion()
    {
        files::g_files.erase(kDoodadDb2);
        const auto dbc = MadeUpDoodadDbc();
        files::g_files[kDoodadDbc] = dbc;
        test::wdc5w::Section s;
        s.rows = {Row{1, {1002, 0, 0, 0, 0, 0, 0, 0, 0}, {}}, Row{9, {1001, 2, 0, 0, 0, 0, 0, 0, 0}, {}}};
        files::g_files[kDoodadDb2] = test::wdc5w::Write(bindings::kGroundEffectDoodad.layout,
                                                        std::vector<uint16_t>(9, 1), std::vector<uint8_t>(9, 32), {s});
        std::unique_ptr<DoodadTable> wow(NewDoodad()), ours(NewDoodad());
        files::g_files.erase(kDoodadDb2);
        WowLoad(*wow);
        files::g_files[kDoodadDb2] = test::wdc5w::Write(bindings::kGroundEffectDoodad.layout,
                                                        std::vector<uint16_t>(9, 1), std::vector<uint8_t>(9, 32), {s});
        NativeLoad(*ours);
        const auto& r = tables::GroundEffectDoodadReport();
        std::string why;
        Check(r.stockRows == 3 && r.addedRows == 1 && r.shadowedRows == 1, "union doodad: the .dbc's 3 rows, 1 retail id added");
        Check(SameStock(*wow, *ours, DbcStrings(dbc), why), ("union doodad: the .dbc's rows and paths as Wow.exe loads them " + why).c_str());
        Check(std::string(Rec(ours->db, 1)->m_doodadpath) == "ElwFlo01.mdl" &&
              std::string(Rec(ours->db, 9)->m_doodadpath) == "Elwynn\\ElwGra01.m2" && Rec(ours->db, 9)->m_flags == 2,
              "union doodad: id 1 the client's own path, id 9 the retail model's");
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    files::Install();
    wxl_db2::names::SetListfileFallback(true);   // these tests name models through listfile.csv
    // The root listfile the names service reads through the client's file layer (looked up once, before any map).
    const std::string listfile = "1001;World/NoDXT/Detail/Elwynn/ElwGra01.m2\n1002;world/expansion08/doodads/9pebble01.m2\n"
                                 "1003;world/nodxt/detail/Tree01.m2\n";
    files::g_files["listfile.csv"] = std::vector<uint8_t>(listfile.begin(), listfile.end());
    const std::vector<uint8_t> keep = files::g_files["listfile.csv"];
    wxl_db2::names::Name(1);
    StockCase<TextureTable>("made-up GroundEffectTexture.dbc", MadeUpTextureDbc(), kTextureDbc, NewTexture, [](TextureTable& t) { Baseline(t); });
    StockCase<DoodadTable>("made-up GroundEffectDoodad.dbc", MadeUpDoodadDbc(), kDoodadDbc, NewDoodad, [](DoodadTable& t) { Baseline(t); });
    // Every archive copy of the client's own files (WXL_DB2_GROUND_DBC: a folder of .dbc files; skipped without).
    if (const char* dir = std::getenv("WXL_DB2_GROUND_DBC"); dir && *dir)
        for (const auto& entry : std::filesystem::directory_iterator(dir))
        {
            std::ifstream in(entry.path(), std::ios::binary);
            std::vector<uint8_t> dbc((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (dbc.size() < 20 || std::memcmp(dbc.data(), "WDBC", 4))
                continue;
            uint32_t columns;
            std::memcpy(&columns, dbc.data() + 8, 4);
            const std::string label = entry.path().filename().string();
            // Another column count is a layout Wow.exe itself refuses (fatally): not one of the client's.
            if (columns == 11 && label.find("Texture") != std::string::npos)
                StockCase<TextureTable>(label.c_str(), dbc, kTextureDbc, NewTexture, [](TextureTable& t) { Baseline(t); });
            else if (columns == 3 && label.find("Doodad") != std::string::npos)
                StockCase<DoodadTable>(label.c_str(), dbc, kDoodadDbc, NewDoodad, [](DoodadTable& t) { Baseline(t); });
        }
    TextureUnion();
    files::g_files["listfile.csv"] = keep;
    DoodadNames();
    DoodadUnion();
    return wxl::stock::Result();
}
