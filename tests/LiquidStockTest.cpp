// SPDX-License-Identifier: GPL-3.0-or-later
// The liquid tables' replaced loads beside Wow.exe's own: the client's .dbc byte for byte, made-up DB2 files into
// the client's records (keyed sections, copies, strings, a refused layout), and the memory each load keeps.

#include "LiquidFixture.hpp"
#include "Wdc5Writer.hpp"
#include "tables/LiquidTables.hpp"
#include "tables/gen/LiquidMaterialBinding.gen.hpp"
#include "tables/gen/LiquidTypeBinding.gen.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <map>
#include <set>
#include <utility>

namespace
{
    using namespace test;
    using wxl_db2::gen::LiquidMaterialRec;
    using wxl_db2::gen::LiquidTypeRec;
    namespace bindings = wxl_db2::bindings;
    namespace tables = wxl_db2::tables;

    constexpr const char* kTypeDbc = "dbfilesclient\\liquidtype.dbc";
    constexpr const char* kMaterialDbc = "dbfilesclient\\liquidmaterial.dbc";
    constexpr const char* kTypeDb2 = "dbfilesclient\\liquidtype.db2";
    constexpr const char* kMaterialDb2 = "dbfilesclient\\liquidmaterial.db2";

    /// A .dbc in the client's layout: `columns` 32-bit values a row, string columns given as text.
    std::vector<uint8_t> Dbc(uint32_t columns, const std::vector<std::vector<uint32_t>>& rows,
                             const std::vector<std::map<uint32_t, std::string>>& texts)
    {
        std::string strings(1, '\0');
        std::vector<uint8_t> out(20);
        for (size_t r = 0; r < rows.size(); ++r)
            for (uint32_t c = 0; c < columns; ++c)
            {
                uint32_t v = c < rows[r].size() ? rows[r][c] : 0;
                if (auto t = texts[r].find(c); t != texts[r].end())
                    v = t->second.empty() ? 0 : static_cast<uint32_t>(strings.size()), strings += t->second, strings += '\0';
                out.insert(out.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4);
            }
        const uint32_t head[5] = {0x43424457, uint32_t(rows.size()), columns, columns * 4, uint32_t(strings.size())};
        std::memcpy(out.data(), head, sizeof head);
        out.insert(out.end(), strings.begin(), strings.end());
        return out;
    }

    std::vector<uint8_t> MadeUpTypeDbc()
    {
        std::vector<std::vector<uint32_t>> rows;
        std::vector<std::map<uint32_t, std::string>> texts;
        for (uint32_t id : {5u, 2u, 9u})
        {
            std::vector<uint32_t> v(45, 0);
            v[0] = id, v[2] = 15 + id, v[4] = 1000 + id, v[14] = id % 3 + 1, v[41] = id;
            rows.push_back(v);
            texts.push_back({{1, "Liquid " + std::to_string(id)}, {15, "XTextures\\river\\lake_a.%d.blp"}, {16, id == 2 ? "" : "proceduralRiverDepthTex"},
                             {17, ""}, {18, ""}, {19, ""}, {20, ""}});
        }
        return Dbc(45, rows, texts);
    }

    std::vector<uint8_t> MadeUpMaterialDbc()
    {
        return Dbc(3, {{1, 0, 1}, {2, 1, 0}, {3, 0, 1}}, {{}, {}, {}});
    }

    /// Wow.exe's own load and the replaced one (and its baseline) of the same .dbc, no DB2 in the archives.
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

    void Baseline(TypeTable& t);
    void Baseline(MaterialTable& t);

    /// LiquidMaterial from a made-up DB2 alone (no .dbc): a keyed section without its key left out, a keyed
    /// readable one, a copy.
    test::wdc5w::Section g_plain, g_keyed, g_decrypted;
    void MaterialDb2()
    {
        using test::wdc5w::Row;
        test::wdc5w::Section plain, keyed, decrypted;
        plain.rows = {Row{3, {1, 0xFF}, {}}, Row{1, {0, 2}, {}}};
        plain.copies = {{7, 3}};
        keyed.rows = {Row{9, {5, 5}, {}}};
        keyed.key = 0x1234, keyed.zeroed = true;
        decrypted.rows = {Row{12, {3, 3}, {}}};
        decrypted.key = 0x5678;
        g_plain = plain, g_keyed = keyed, g_decrypted = decrypted;
        files::g_files.clear();
        files::g_files[kMaterialDb2] = test::wdc5w::Write(bindings::kLiquidMaterial.layout, {1, 1}, {32, 8}, {plain, keyed, decrypted});
        std::unique_ptr<MaterialTable> t(NewMaterial());
        files::ResetPeak();
        const size_t before = files::g_live;
        NativeLoad(*t);
        const auto& r = tables::LiquidMaterialReport();
        const auto& d = t->db;
        auto rec = [&](int32_t id) { return id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr; };
        Check(r.outcome == tables::Outcome::Loaded && d.m_loaded == 1 && d.m_numRecords == 4, "DB2 material: 2 + 1 rows and a copy loaded");
        Check(r.encryptedSections == 2 && r.encryptedSkipped == 1 && !rec(9), "DB2 material: the keyed section without its key left out, counted");
        Check(rec(12) && rec(12)->m_lvf == 3 && rec(12)->m_flags == 3, "DB2 material: the keyed section with its records read");
        Check(rec(3) && rec(3)->m_lvf == -1 && rec(3)->m_flags == 1 && rec(1) && rec(1)->m_lvf == 2, "DB2 material: fields bound, a signed 8-bit column sign-extended");
        Check(rec(7) && rec(7)->m_id == 7 && rec(7)->m_lvf == -1 && rec(7)->m_flags == 1, "DB2 material: the copy is its source with its own id");
        Check(d.m_minID == 1 && d.m_maxID == 12 && !rec(2) && d.m_records[0].m_id == 3 && d.m_records[3].m_id == 7,
              "DB2 material: records in file order, the index over ids 1-12 as the client builds it");
        Check(files::g_live - before == r.recordBytes + r.byIdBytes + r.stringBytes && r.stringBytes == 1,
              "DB2 material: the file freed, records + index + an empty string block kept");
        Check(files::g_peak - before == r.peakBytes, "DB2 material: the peak is the file and the table at once");
    }

    /// LiquidType from a made-up DB2 alone (no .dbc) over two sections: every bound field, strings, the ids not carried.
    std::vector<uint8_t> g_typeDb2;
    std::vector<std::pair<uint32_t, std::map<size_t, std::string>>> g_typeTexts;
    void TypeDb2()
    {
        using test::wdc5w::Row;
        const std::vector<uint16_t> shapes(bindings::kLiquidTypeShapes, std::end(bindings::kLiquidTypeShapes));
        std::vector<uint8_t> widths(shapes.size(), 32);
        size_t flat = 0;
        std::vector<size_t> first;
        for (uint16_t s : shapes)
            first.push_back(flat), flat += s;
        auto make = [&](uint32_t id, const char* name) {
            Row r{id, std::vector<uint32_t>(flat, 0), {}};
            r.texts[first[0]] = name;
            for (uint32_t k = 0; k < 6; ++k)
                r.texts[first[1] + k] = k < 3 ? "XTextures\\ocean\\ocean_h.%d.blp" + std::string(k ? "x" : "") + std::to_string(id * 10 + k) : "";
            r.values[first[2]] = 0x400 | id;                  // Flags
            r.values[first[4]] = 1114;                        // SoundID: a SoundKit id
            r.values[first[10]] = id == 947 ? 0 : 77;         // LightID
            float depth = 30.5f + float(id);
            std::memcpy(&r.values[first[6]], &depth, 4);       // MaxDarkenDepth
            r.values[first[14]] = 13;                          // MaterialID
            r.values[first[17] + 2] = 0xDEAD;                  // Color[2]: no field
            for (uint32_t k = 0; k < 38; ++k)
            {
                float f = float(k) + 0.25f;
                std::memcpy(&r.values[first[18] + k], &f, 4);
            }
            for (uint32_t k = 0; k < 4; ++k)
                r.values[first[19] + k] = 100 * k + id;
            return r;
        };
        test::wdc5w::Section a, b;
        a.rows = {make(947, "Kul Tiras Ocean"), make(2, "Ocean")};
        b.rows = {make(1336, "Last")};
        b.copies = {{1400, 2}};
        files::g_files.clear();
        g_typeDb2 = test::wdc5w::Write(bindings::kLiquidType.layout, shapes, widths, {a, b});
        files::g_files[kTypeDb2] = g_typeDb2;
        for (const Row& row : {a.rows[0], a.rows[1], b.rows[0]})
            g_typeTexts.push_back({row.id, {row.texts.begin(), row.texts.end()}});
        std::unique_ptr<TypeTable> t(NewType());
        NativeLoad(*t);
        const auto& r = tables::LiquidTypeReport();
        Check(r.outcome == tables::Outcome::Loaded && t->db.m_numRecords == 4 && r.copies == 1, "DB2 type: two sections and a copy loaded");
        bool fields = true, strings = true;
        for (const Row& row : {a.rows[0], a.rows[1], b.rows[0]})
        {
            const auto* rec = static_cast<const LiquidTypeRec*>(WowGetRecord(*t, int32_t(row.id)));
            if (!rec) { fields = false; continue; }
            float depth;
            std::memcpy(&depth, &row.values[first[6]], 4);
            fields &= rec->m_id == int32_t(row.id) && rec->m_flags == int32_t(0x400 | row.id) && rec->m_maxDarkenDepth == depth &&
                      rec->m_materialID == 13 && rec->m_soundID == 0 && rec->m_lightID == 0 && rec->m_spellID == 0 &&
                      rec->m_color[0] == 0 && rec->m_color[1] == 0 && rec->m_float[17] == 17.25f && rec->m_int[3] == int32_t(300 + row.id);
            strings &= std::string(rec->m_name) == row.texts.at(first[0]) && std::string(rec->m_texture[2]) == row.texts.at(first[1] + 2) &&
                       rec->m_texture[4][0] == 0 && rec->m_texture[4] >= t->db.m_strings && rec->m_name >= t->db.m_strings &&
                       rec->m_name < t->db.m_strings + r.stringBytes;
        }
        Check(fields, "DB2 type: Wow.exe's GetRecord finds every row, each bound field as the file has it, the others zero");
        Check(strings, "DB2 type: names and textures packed into the table's own string block");
        const auto* copy = static_cast<const LiquidTypeRec*>(WowGetRecord(*t, 1400));
        const auto* source = static_cast<const LiquidTypeRec*>(WowGetRecord(*t, 2));
        Check(copy && source && copy->m_id == 1400 && copy->m_name == source->m_name && !WowGetRecord(*t, 3) && !WowGetRecord(*t, 2000),
              "DB2 type: the copy shares its source's strings; ids the table lacks give none");
        Check(r.untranslated[0] == 4 && r.untranslated[1] == 0 && r.untranslated[2] == 3,
              "DB2 type: the rows carrying a SoundKit, Spell or Light id counted (4, 0, 3)");
        std::set<std::string> unique;
        for (const Row& row : {a.rows[0], a.rows[1], b.rows[0]})
            for (const auto& [element, text] : row.texts)
                if (!text.empty())
                    unique.insert(text);
        size_t want = 1;
        for (const std::string& u : unique)
            want += u.size() + 1;
        Check(r.stringBytes == want,
              "DB2 type: the string block holds the bound strings once");
    }

    /// LiquidMaterial: the client's .dbc (ids 1, 2, 3) and the DB2 above: the .dbc's rows kept as Wow.exe loads
    /// them, the DB2 adding only the ids the .dbc lacks (12, and the copy 7 of its own row 3).
    void MaterialUnion()
    {
        const auto dbc = MadeUpMaterialDbc();
        files::g_files.clear();
        files::g_files[kMaterialDbc] = dbc;
        std::unique_ptr<MaterialTable> wow(NewMaterial()), t(NewMaterial());
        WowLoad(*wow);
        files::g_files[kMaterialDb2] = test::wdc5w::Write(bindings::kLiquidMaterial.layout, {1, 1}, {32, 8}, {g_plain, g_keyed, g_decrypted});
        files::ResetPeak();
        const size_t before = files::g_live;
        NativeLoad(*t);
        const auto& r = tables::LiquidMaterialReport();
        const auto& d = t->db;
        auto rec = [&](int32_t id) { return id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr; };
        std::string why;
        const bool sameMaterial = SameStock(*wow, *t, DbcStrings(dbc), why);
        Check(sameMaterial, ("union material: ids 1-3 as Wow.exe loads the .dbc" + (why.empty() ? "" : " (" + why + ")")).c_str());
        Check(r.outcome == tables::Outcome::Loaded && d.m_numRecords == 5 && r.stockRows == 3 && r.addedRows == 2 && r.shadowedRows == 2,
              "union material: 3 rows of the .dbc kept, 2 added, the DB2's rows of ids 1 and 3 left out");
        Check(rec(3) && rec(3)->m_lvf == 0 && rec(12) && rec(12)->m_lvf == 3 && rec(7) && rec(7)->m_lvf == -1 && !rec(9) &&
              d.m_records[3].m_id == 12 && d.m_records[4].m_id == 7 && d.m_minID == 1 && d.m_maxID == 12,
              "union material: the .dbc's row 3 kept, the added rows after the .dbc's in file order, one index over 1-12");
        Check(files::g_live - before == r.recordBytes + r.byIdBytes + r.stringBytes && files::g_peak - before == r.peakBytes,
              "union material: one table kept (the client's first tables and the file freed), the peak as reported");
    }

    /// LiquidType: the client's .dbc (ids 5, 2, 9) and the DB2 above (947, 2, 1336, the copy 1400 of its own 2).
    void TypeUnion()
    {
        const auto dbc = MadeUpTypeDbc();
        files::g_files.clear();
        files::g_files[kTypeDbc] = dbc;
        std::unique_ptr<TypeTable> wow(NewType()), t(NewType());
        WowLoad(*wow);
        files::g_files[kTypeDb2] = g_typeDb2;
        files::ResetPeak();
        const size_t before = files::g_live;
        NativeLoad(*t);
        const auto& r = tables::LiquidTypeReport();
        std::string why;
        const bool sameType = SameStock(*wow, *t, DbcStrings(dbc), why);
        Check(sameType, ("union type: ids 5, 2, 9 as Wow.exe loads the .dbc, strings at the same offsets" + (why.empty() ? "" : " (" + why + ")")).c_str());
        Check(r.outcome == tables::Outcome::Loaded && t->db.m_numRecords == 6 && r.stockRows == 3 && r.addedRows == 3 && r.shadowedRows == 1,
              "union type: 3 rows of the .dbc kept, 947, 1336 and 1400 added, the DB2's row 2 left out");
        const auto* two = static_cast<const LiquidTypeRec*>(WowGetRecord(*t, 2));
        const auto* copy = static_cast<const LiquidTypeRec*>(WowGetRecord(*t, 1400));
        bool added = two && std::string(two->m_name) == "Liquid 2" && copy && std::string(copy->m_name) == "Ocean";
        std::set<std::string> unique;
        for (const auto& [id, texts] : g_typeTexts)
        {
            const auto* rec = static_cast<const LiquidTypeRec*>(WowGetRecord(*t, int32_t(id)));
            if (id == 2)
            {
                for (const auto& [element, text] : texts)
                    if (!text.empty())
                        unique.insert(text);
                continue;
            }
            added &= rec && rec->m_id == int32_t(id) && rec->m_flags == int32_t(0x400 | id) && std::string(rec->m_name) == texts.begin()->second &&
                     rec->m_name >= t->db.m_strings + DbcStrings(dbc) && rec->m_texture[4] == t->db.m_strings;
            for (const auto& [element, text] : texts)
                if (!text.empty())
                    unique.insert(text);
        }
        Check(added, "union type: Wow.exe's GetRecord finds the .dbc's 2 and the added rows as the file has them, their texts after the .dbc's");
        size_t want = DbcStrings(dbc);
        for (const std::string& u : unique)
            want += u.size() + 1;
        Check(r.stringBytes == want && r.untranslated[0] == 3 && r.untranslated[2] == 2,
              "union type: one string block, the .dbc's bytes then the added texts once; ids not carried counted on added rows (3, 0, 2)");
        Check(files::g_live - before == r.recordBytes + r.byIdBytes + r.stringBytes && files::g_peak - before == r.peakBytes,
              "union type: one table kept, the peak as reported");
    }

    /// A DB2 of another layout is refused whole: the client's own .dbc loads as Wow.exe loads it.
    void Refused()
    {
        files::g_files.clear();
        const auto dbc = MadeUpTypeDbc();
        files::g_files[kTypeDbc] = dbc;
        test::wdc5w::Section s;
        s.rows = {test::wdc5w::Row{1, std::vector<uint32_t>(76, 0), {}}};
        const std::vector<uint16_t> shapes(bindings::kLiquidTypeShapes, std::end(bindings::kLiquidTypeShapes));
        files::g_files[kTypeDb2] = test::wdc5w::Write(0x12345678, shapes, std::vector<uint8_t>(shapes.size(), 32), {s});
        std::unique_ptr<TypeTable> wow(NewType()), ours(NewType());
        WowLoad(*wow);
        const size_t before = files::g_live;
        NativeLoad(*ours);
        std::string why;
        Check(tables::LiquidTypeReport().outcome == tables::Outcome::Refused && Same(*wow, *ours, DbcStrings(dbc), why),
              "refused DB2 (another layout): nothing written, the .dbc loaded as Wow.exe loads it");
        Check(files::g_live - before == ours->Kept(DbcStrings(dbc)), "refused DB2: its buffer freed");
    }

    /// An empty table stays unloaded, as the client leaves an empty .dbc.
    void Empty()
    {
        files::g_files.clear();
        files::g_files[kMaterialDbc] = Dbc(3, {}, {});
        std::unique_ptr<MaterialTable> wow(NewMaterial()), ours(NewMaterial());
        WowLoad(*wow);
        files::g_files[kMaterialDb2] = test::wdc5w::Write(bindings::kLiquidMaterial.layout, {1, 1}, {32, 8}, {test::wdc5w::Section{}});
        NativeLoad(*ours);
        Check(!wow->db.m_loaded && !ours->db.m_loaded && !wow->db.m_numRecords && !ours->db.m_numRecords && !ours->db.m_records,
              "empty table: left unloaded as Wow.exe leaves an empty .dbc");
    }
}

namespace wxl_db2::gen
{
    void __fastcall WowClientDB_Common_LiquidTypeRec_Load(WowClientDB_Common_LiquidTypeRec*, void*, const char*, int32_t);
    void __fastcall WowClientDB_Common_LiquidMaterialRec_Load(WowClientDB_Common_LiquidMaterialRec*, void*, const char*, int32_t);
}

namespace
{
    void Baseline(TypeTable& t) { wxl_db2::gen::WowClientDB_Common_LiquidTypeRec_Load(&t.db, nullptr, "test", 1); }
    void Baseline(MaterialTable& t) { wxl_db2::gen::WowClientDB_Common_LiquidMaterialRec_Load(&t.db, nullptr, "test", 1); }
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
    StockCase<TypeTable>("made-up LiquidType.dbc", MadeUpTypeDbc(), kTypeDbc, NewType, [](TypeTable& t) { Baseline(t); });
    StockCase<MaterialTable>("made-up LiquidMaterial.dbc", MadeUpMaterialDbc(), kMaterialDbc, NewMaterial, [](MaterialTable& t) { Baseline(t); });

    // Every archive copy of the client's own files (WXL_DB2_STOCK_DBC: a folder of .dbc files; skipped without).
    if (const char* dir = std::getenv("WXL_DB2_STOCK_DBC"); dir && *dir)
        for (const auto& entry : std::filesystem::directory_iterator(dir))
        {
            std::ifstream in(entry.path(), std::ios::binary);
            std::vector<uint8_t> dbc((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (dbc.size() < 20 || std::memcmp(dbc.data(), "WDBC", 4))
                continue;
            uint32_t columns;
            std::memcpy(&columns, dbc.data() + 8, 4);
            const std::string label = entry.path().filename().string();
            if (columns == 45)
                StockCase<TypeTable>(label.c_str(), dbc, kTypeDbc, NewType, [](TypeTable& t) { Baseline(t); });
            else if (columns == 3)
                StockCase<MaterialTable>(label.c_str(), dbc, kMaterialDbc, NewMaterial, [](MaterialTable& t) { Baseline(t); });
        }
    MaterialDb2();
    TypeDb2();
    MaterialUnion();
    TypeUnion();
    Refused();
    Empty();
    return wxl::stock::Result();
}
