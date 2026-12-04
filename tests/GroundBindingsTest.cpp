// SPDX-License-Identifier: GPL-3.0-or-later
// Retail GroundEffectTexture and GroundEffectDoodad DB2 files through the replaced loads, every record field (the
// doodads' model paths too) against an independent reader's dump (WXL_DB2_DIR, WXL_DB2_ORACLE; skipped without),
// joined to the client's own .dbc (WXL_DB2_GROUND_DBC) and to a pack's converted ones (WXL_DB2_PACK), with memory.

#include "GroundFixture.hpp"
#include "names/PackNames.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>

namespace
{
    using namespace test;
    using wxl_db2::client::GroundEffectDoodadRec;
    using wxl_db2::client::GroundEffectTextureRec;
    namespace tables = wxl_db2::tables;

    struct Member
    {
        size_t offset;
        char kind;   // i or s
    };

    std::vector<Member> TextureMembers()
    {
        using R = GroundEffectTextureRec;
        std::vector<Member> m = {{offsetof(R, m_id), 'i'}};
        for (size_t k = 0; k < 4; ++k) m.push_back({offsetof(R, m_doodadID) + 4 * k, 'i'});
        for (size_t k = 0; k < 4; ++k) m.push_back({offsetof(R, m_doodadWeight) + 4 * k, 'i'});
        m.push_back({offsetof(R, m_density), 'i'});
        m.push_back({offsetof(R, m_sound), 'i'});
        return m;
    }

    std::vector<Member> DoodadMembers()
    {
        using R = GroundEffectDoodadRec;
        return {{offsetof(R, m_id), 'i'}, {offsetof(R, m_doodadpath), 's'}, {offsetof(R, m_flags), 'i'}};
    }

    /// Every dumped row's record, field by field. With `stock` (the client's own .dbc as Wow.exe loads it), the rows
    /// of the ids it holds are its own: only the others are compared.
    template <class T>
    void Compare(const char* table, const T& t, const std::string& dump, const std::vector<Member>& members,
                 const T* stock = nullptr)
    {
        std::ifstream in(dump, std::ios::binary);
        uint32_t rows = 0, fields = 0;
        std::string word, line;
        in >> word >> rows >> word >> fields;
        std::getline(in, line);
        uint32_t equal = 0, checked = 0, owned = 0;
        std::string first;
        for (uint32_t r = 0; r < rows && std::getline(in, line); ++r)
        {
            const int32_t id = std::atoi(line.c_str() + 4);
            const bool own = stock && Rec(stock->db, id);
            owned += own;
            const auto* rec = reinterpret_cast<const uint8_t*>(Rec(t.db, id));
            bool same = rec != nullptr;
            for (uint32_t f = 0; f < fields && std::getline(in, line); ++f)
            {
                if (own)
                    continue;
                ++checked;
                if (!rec || f >= members.size() || line[0] != members[f].kind)
                {
                    same = false;
                    continue;
                }
                bool ok;
                if (line[0] == 's')
                {
                    const char* text;
                    std::memcpy(&text, rec + members[f].offset, sizeof text);
                    ok = line.substr(2) == text;
                }
                else
                {
                    int32_t got;
                    std::memcpy(&got, rec + members[f].offset, 4);
                    ok = got == std::strtol(line.c_str() + 2, nullptr, 10);
                }
                if (!ok && first.empty())
                    first = "id " + std::to_string(id) + " member " + std::to_string(f);
                same &= ok;
            }
            equal += same && !own;
        }
        const uint32_t stockRows = stock ? uint32_t(stock->db.m_numRecords) : 0;
        std::printf("     %s: %u of %u rows equal the reader's, %u fields checked, %u rows the client's own%s%s\n", table,
                    equal, rows - owned, checked, owned, first.empty() ? "" : "; first difference: ", first.c_str());
        Check(rows && equal == rows - owned && uint32_t(t.db.m_numRecords) == rows - owned + stockRows,
              (std::string(table) + (stock ? ": every retail row of an id the .dbc lacks equals the independent reader's"
                                           : ": every retail row equals the independent reader's, field by field")).c_str());
    }

    void Memory(const char* table, const tables::Report& r, size_t stockKept, size_t stockFile)
    {
        std::printf("     memory %s: %u rows (%u of the .dbc, %u added, %u retail rows of its ids left out, %u copies); "
                    "kept %zu (records %zu + index %zu + strings %zu) | stock %zu (.dbc %zu) | .db2 %zu | peak %zu; "
                    "%u model ids unnamed\n", table, r.rows, r.stockRows, r.addedRows, r.shadowedRows, r.copies,
                    r.recordBytes + r.byIdBytes + r.stringBytes, r.recordBytes, r.byIdBytes, r.stringBytes, stockKept,
                    stockFile, r.fileBytes, r.peakBytes, r.unnamed);
    }

    template <class T, class N>
    size_t StockKept(const std::vector<uint8_t>& dbc, const char* name, N newTable)
    {
        if (dbc.empty())
            return 0;
        files::g_files[name] = dbc;
        std::unique_ptr<T> t(newTable());
        WowLoad(*t);
        files::g_files.erase(name);
        return t->Kept(DbcStrings(dbc));
    }

    std::vector<uint8_t> ReadAll(const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }

    /// The client's file beside the retail DB2: its rows as Wow.exe loads them, the DB2's other ids equal the reader's.
    template <class T, class N>
    void Union(const char* label, const std::vector<uint8_t>& dbc, const char* name, N newTable, const std::string& dump,
               const std::vector<Member>& members, const tables::Report& (*report)())
    {
        std::string why;
        files::g_files[name] = dbc;
        std::unique_ptr<T> wow(newTable()), ours(newTable());
        WowLoad(*wow);
        files::ResetPeak();
        const size_t before = files::g_live;
        NativeLoad(*ours);
        const tables::Report r = report();
        Check(SameStock(*wow, *ours, DbcStrings(dbc), why), (std::string(label) + ": the .dbc's ids as Wow.exe loads them " + why).c_str());
        Check(files::g_live - before == r.recordBytes + r.byIdBytes + r.stringBytes && files::g_peak - before == r.peakBytes,
              (std::string(label) + ": one table kept, the peak as reported").c_str());
        Compare(label, *ours, dump, members, wow.get());
        Memory(label, r, wow->Kept(DbcStrings(dbc)), dbc.size());
        files::g_files.erase(name);
    }
}

std::vector<uint8_t> test::GroundDbc(uint32_t columns, const char* named)
{
    std::vector<uint8_t> best;
    const char* dir = std::getenv("WXL_DB2_GROUND_DBC");
    if (!dir || !*dir)
        return best;
    for (const auto& entry : std::filesystem::directory_iterator(dir))
    {
        if (entry.path().filename().string().find(named) == std::string::npos)
            continue;
        const auto dbc = ReadAll(entry.path());
        uint32_t c = 0;
        if (dbc.size() >= 20)
            std::memcpy(&c, dbc.data() + 8, 4);
        if (c == columns && dbc.size() > best.size())
            best = dbc;
    }
    return best;
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dir = std::getenv("WXL_DB2_DIR");
    const char* oracle = std::getenv("WXL_DB2_ORACLE");
    std::string why;
    if (!exe || !dir || !*dir || !oracle || !*oracle || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: needs Wow.exe, WXL_DB2_DIR and WXL_DB2_ORACLE\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    wxl_db2::names::SetListfileFallback(true);   // these tests name models through listfile.csv
    // The models' names: the reader's listfile (the retail doodads' ids) as the data's root listfile.
    files::g_files["listfile.csv"] = ReadAll(std::filesystem::path(oracle) / "listfile.csv");
    wxl_db2::names::Name(1);
    const auto textureDbc = GroundDbc(11, "Texture"), doodadDbc = GroundDbc(3, "Doodad");
    const size_t textureStock = StockKept<TextureTable>(textureDbc, "dbfilesclient\\groundeffecttexture.dbc", NewTexture);
    const size_t doodadStock = StockKept<DoodadTable>(doodadDbc, "dbfilesclient\\groundeffectdoodad.dbc", NewDoodad);
    files::g_folders = {dir};
    const std::string textureDump = std::string(oracle) + "/GroundEffectTexture.txt";
    const std::string doodadDump = std::string(oracle) + "/GroundEffectDoodad.txt";

    std::unique_ptr<TextureTable> texture(NewTexture());
    files::ResetPeak();
    size_t before = files::g_live;
    NativeLoad(*texture);
    const tables::Report t = tables::GroundEffectTextureReport();
    Check(t.outcome == tables::Outcome::Loaded, "GroundEffectTexture.db2 loaded natively");
    Check(files::g_peak - before == t.peakBytes && files::g_live - before == t.recordBytes + t.byIdBytes + t.stringBytes,
          "GroundEffectTexture: the file freed, the peak one file and the table");
    Compare("GroundEffectTexture", *texture, textureDump, TextureMembers());
    Memory("GroundEffectTexture", t, textureStock, textureDbc.size());

    std::unique_ptr<DoodadTable> doodad(NewDoodad());
    files::ResetPeak();
    before = files::g_live;
    NativeLoad(*doodad);
    const tables::Report d = tables::GroundEffectDoodadReport();
    Check(d.outcome == tables::Outcome::Loaded, "GroundEffectDoodad.db2 loaded natively");
    Check(files::g_peak - before == d.peakBytes, "GroundEffectDoodad: the peak one file and the table");
    Compare("GroundEffectDoodad", *doodad, doodadDump, DoodadMembers());
    Memory("GroundEffectDoodad", d, doodadStock, doodadDbc.size());

    // The client's own .dbc beside the retail DB2, as the game's archives hold them.
    if (!textureDbc.empty() && !doodadDbc.empty())
    {
        Union<TextureTable>("union GroundEffectTexture", textureDbc, "dbfilesclient\\groundeffecttexture.dbc", NewTexture,
                            textureDump, TextureMembers(), &tables::GroundEffectTextureReport);
        Union<DoodadTable>("union GroundEffectDoodad", doodadDbc, "dbfilesclient\\groundeffectdoodad.dbc", NewDoodad,
                           doodadDump, DoodadMembers(), &tables::GroundEffectDoodadReport);
    }
    // A pack's converted .dbc files as the client's own (they win for the ids they hold).
    if (const char* pack = std::getenv("WXL_DB2_PACK"); pack && *pack)
    {
        const auto p = std::filesystem::path(pack) / "DBFilesClient";
        const auto packTexture = ReadAll(p / "GroundEffectTexture.dbc"), packDoodad = ReadAll(p / "GroundEffectDoodad.dbc");
        if (!packTexture.empty() && !packDoodad.empty())
        {
            Union<TextureTable>("pack GroundEffectTexture", packTexture, "dbfilesclient\\groundeffecttexture.dbc", NewTexture,
                                textureDump, TextureMembers(), &tables::GroundEffectTextureReport);
            Union<DoodadTable>("pack GroundEffectDoodad", packDoodad, "dbfilesclient\\groundeffectdoodad.dbc", NewDoodad,
                               doodadDump, DoodadMembers(), &tables::GroundEffectDoodadReport);
        }
    }
    return wxl::stock::Result();
}
