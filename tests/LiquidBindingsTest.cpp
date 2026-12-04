// SPDX-License-Identifier: GPL-3.0-or-later
// Retail LiquidType and LiquidMaterial DB2 files through the replaced loads, every record field against an
// independent reader's dump (WXL_DB2_DIR: a folder holding dbfilesclient\; WXL_DB2_ORACLE: the dump folder;
// skipped without), and the memory each table keeps beside the client's own (WXL_DB2_STOCK_DBC).

#include "LiquidFixture.hpp"
#include "tables/LiquidTables.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>

namespace
{
    using namespace test;
    using wxl_db2::client::LiquidMaterialRec;
    using wxl_db2::client::LiquidTypeRec;
    namespace tables = wxl_db2::tables;

    struct Member
    {
        size_t offset;
        char kind;   // i, f or s
    };

    std::vector<Member> TypeMembers()
    {
        using R = LiquidTypeRec;
        std::vector<Member> m = {{offsetof(R, m_id), 'i'}, {offsetof(R, m_name), 's'}, {offsetof(R, m_flags), 'i'},
                                 {offsetof(R, m_soundBank), 'i'}, {offsetof(R, m_soundID), 'i'}, {offsetof(R, m_spellID), 'i'},
                                 {offsetof(R, m_maxDarkenDepth), 'f'}, {offsetof(R, m_fogDarkenIntensity), 'f'},
                                 {offsetof(R, m_ambDarkenIntensity), 'f'}, {offsetof(R, m_dirDarkenIntensity), 'f'},
                                 {offsetof(R, m_lightID), 'i'}, {offsetof(R, m_particleScale), 'f'},
                                 {offsetof(R, m_particleMovement), 'i'}, {offsetof(R, m_particleTexSlots), 'i'},
                                 {offsetof(R, m_materialID), 'i'}};
        for (size_t k = 0; k < 6; ++k) m.push_back({offsetof(R, m_texture) + 4 * k, 's'});
        for (size_t k = 0; k < 2; ++k) m.push_back({offsetof(R, m_color) + 4 * k, 'i'});
        for (size_t k = 0; k < 18; ++k) m.push_back({offsetof(R, m_float) + 4 * k, 'f'});
        for (size_t k = 0; k < 4; ++k) m.push_back({offsetof(R, m_int) + 4 * k, 'i'});
        return m;
    }

    std::vector<Member> MaterialMembers()
    {
        using R = LiquidMaterialRec;
        return {{offsetof(R, m_id), 'i'}, {offsetof(R, m_lvf), 'i'}, {offsetof(R, m_flags), 'i'}};
    }

    /// Every dumped row's record, field by field; the dump's rows are the table's. With `stock` (the client's own
    /// .dbc as Wow.exe loads it), the rows of the ids it holds are its own: only the others are compared.
    template <class T>
    void Compare(const char* table, const T& t, const std::string& dump, const std::vector<Member>& members,
                 const T* stock = nullptr)
    {
        std::ifstream in(dump);
        uint32_t rows = 0, fields = 0;
        std::string word, line;
        in >> word >> rows >> word >> fields;
        std::getline(in, line);
        uint32_t equal = 0, checked = 0, owned = 0;
        std::string first;
        for (uint32_t r = 0; r < rows && std::getline(in, line); ++r)
        {
            const int32_t id = std::atoi(line.c_str() + 4);
            if (stock && id >= stock->db.m_minID && id <= stock->db.m_maxID && stock->db.m_recordsById[id - stock->db.m_minID])
            {
                ++owned;
                for (uint32_t f = 0; f < fields && std::getline(in, line); ++f)
                {
                }
                continue;
            }
            const auto& d = t.db;
            const uint8_t* rec = id >= d.m_minID && id <= d.m_maxID && d.m_recordsById[id - d.m_minID]
                                     ? reinterpret_cast<const uint8_t*>(d.m_recordsById[id - d.m_minID]) : nullptr;
            bool same = rec != nullptr;
            for (uint32_t f = 0; f < fields && std::getline(in, line); ++f)
            {
                ++checked;
                if (!rec || f >= members.size() || line[0] != members[f].kind)
                {
                    same = false;
                    continue;
                }
                const uint8_t* at = rec + members[f].offset;
                bool ok;
                if (line[0] == 's')
                {
                    const char* text;
                    std::memcpy(&text, at, sizeof text);
                    ok = line.substr(2) == text;
                }
                else
                {
                    uint32_t got, want = line[0] == 'f' ? uint32_t(std::strtoul(line.c_str() + 2, nullptr, 16))
                                                        : uint32_t(std::strtol(line.c_str() + 2, nullptr, 10));
                    std::memcpy(&got, at, 4);
                    ok = got == want;
                }
                if (!ok && first.empty())
                    first = "id " + std::to_string(id) + " member " + std::to_string(f);
                same &= ok;
            }
            equal += same;
        }
        const uint32_t stockRows = stock ? uint32_t(stock->db.m_numRecords) : 0;
        std::printf("     %s: %u of %u rows equal the reader's, %u fields checked, %u rows the client's own%s%s\n", table,
                    equal, rows - owned, checked, owned, first.empty() ? "" : "; first difference: ", first.c_str());
        Check(rows && equal == rows - owned && uint32_t(t.db.m_numRecords) == rows - owned + stockRows,
              (std::string(table) + (stock ? ": every retail row of an id the .dbc lacks equals the independent reader's, field by field"
                                           : ": every retail row equals the independent reader's, field by field")).c_str());
    }

    void Memory(const char* table, const tables::Report& r, size_t stockKept, size_t stockFile)
    {
        std::printf("     memory %s: kept %zu (records %zu + index %zu + strings %zu; the file's strings %zu) | stock %zu "
                    "(.dbc %zu) | .db2 %zu | peak %zu\n", table, r.recordBytes + r.byIdBytes + r.stringBytes, r.recordBytes,
                    r.byIdBytes, r.stringBytes, r.sourceStringBytes, stockKept, stockFile, r.fileBytes, r.peakBytes);
        std::printf("     %s: %u rows (%u copies), %u sections, %u under a key (%u rows left out)", table, r.rows, r.copies,
                    r.sections, r.encryptedSections, r.encryptedSkipped);
        for (int u = 0; u < 3; ++u)
            std::printf("%s%u", u ? "/" : "; not carried ", r.untranslated[u]);
        std::printf("\n");
    }

    /// The largest copy of a stock .dbc of `columns` in the folder, for the memory table.
    std::vector<uint8_t> StockDbc(uint32_t columns)
    {
        std::vector<uint8_t> best;
        const char* dir = std::getenv("WXL_DB2_STOCK_DBC");
        if (!dir || !*dir)
            return best;
        for (const auto& entry : std::filesystem::directory_iterator(dir))
        {
            std::ifstream in(entry.path(), std::ios::binary);
            std::vector<uint8_t> dbc((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            uint32_t c = 0;
            if (dbc.size() >= 20)
                std::memcpy(&c, dbc.data() + 8, 4);
            if (c == columns && dbc.size() > best.size())
                best = dbc;
        }
        return best;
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
    const auto typeDbc = StockDbc(45), materialDbc = StockDbc(3);
    const size_t typeStock = StockKept<TypeTable>(typeDbc, "dbfilesclient\\liquidtype.dbc", NewType);
    const size_t materialStock = StockKept<MaterialTable>(materialDbc, "dbfilesclient\\liquidmaterial.dbc", NewMaterial);
    files::g_folders = {dir};

    std::unique_ptr<TypeTable> type(NewType());
    files::ResetPeak();
    size_t before = files::g_live;
    NativeLoad(*type);
    const tables::Report typeReport = tables::LiquidTypeReport();
    Check(typeReport.outcome == tables::Outcome::Loaded, "LiquidType.db2 loaded natively");
    Check(files::g_peak - before == typeReport.peakBytes && files::g_live - before == typeReport.recordBytes +
          typeReport.byIdBytes + typeReport.stringBytes, "LiquidType: the file freed, the peak one file and the table");
    Compare("LiquidType", *type, std::string(oracle) + "/LiquidType.txt", TypeMembers());

    std::unique_ptr<MaterialTable> material(NewMaterial());
    files::ResetPeak();
    before = files::g_live;
    NativeLoad(*material);
    const tables::Report materialReport = tables::LiquidMaterialReport();
    Check(materialReport.outcome == tables::Outcome::Loaded, "LiquidMaterial.db2 loaded natively");
    Check(files::g_peak - before == materialReport.peakBytes, "LiquidMaterial: the peak one file and the table");
    Compare("LiquidMaterial", *material, std::string(oracle) + "/LiquidMaterial.txt", MaterialMembers());

    Memory("LiquidType", typeReport, typeStock, typeDbc.size());
    Memory("LiquidMaterial", materialReport, materialStock, materialDbc.size());

    // The client's own .dbc beside the retail DB2, as the game's archives hold them: its rows kept, the DB2's others added.
    if (!typeDbc.empty() && !materialDbc.empty())
    {
        std::string why;
        files::g_files["dbfilesclient\\liquidtype.dbc"] = typeDbc;
        files::g_files["dbfilesclient\\liquidmaterial.dbc"] = materialDbc;
        std::unique_ptr<TypeTable> wowType(NewType()), unionType(NewType());
        std::unique_ptr<MaterialTable> wowMaterial(NewMaterial()), unionMaterial(NewMaterial());
        WowLoad(*wowType), WowLoad(*wowMaterial);
        NativeLoad(*unionType);
        const tables::Report t = tables::LiquidTypeReport();
        NativeLoad(*unionMaterial);
        const tables::Report m = tables::LiquidMaterialReport();
        const bool sameType = SameStock(*wowType, *unionType, DbcStrings(typeDbc), why);
        Check(sameType, ("union LiquidType: the .dbc's ids as Wow.exe loads them" + (why.empty() ? "" : " (" + why + ")")).c_str());
        Check(SameStock(*wowMaterial, *unionMaterial, DbcStrings(materialDbc), why), "union LiquidMaterial: the .dbc's ids as Wow.exe loads them");
        Compare("union LiquidType", *unionType, std::string(oracle) + "/LiquidType.txt", TypeMembers(), wowType.get());
        Compare("union LiquidMaterial", *unionMaterial, std::string(oracle) + "/LiquidMaterial.txt", MaterialMembers(), wowMaterial.get());
        for (const auto& [name, r] : {std::pair<const char*, const tables::Report&>{"LiquidType", t}, {"LiquidMaterial", m}})
            std::printf("     union %s: %u rows of the .dbc kept, %u added, %u retail rows of its ids left out; kept %zu "
                        "(records %zu + index %zu + strings %zu), peak %zu\n", name, r.stockRows, r.addedRows, r.shadowedRows,
                        r.recordBytes + r.byIdBytes + r.stringBytes, r.recordBytes, r.byIdBytes, r.stringBytes, r.peakBytes);
    }
    return wxl::stock::Result();
}
