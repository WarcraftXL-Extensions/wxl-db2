// SPDX-License-Identifier: GPL-3.0-or-later
// The liquid tables of a reduced export read natively: every row equals the full retail file's row of its id, field by
// field (the arrays the export keeps), and the ids a map uses resolve beside the client's own .dbc to a type and a
// material. WXL_DB2_EXPORT_DIR: the export's DBFilesClient folder; WXL_DB2_REFERENCE_DIR: a flat folder of the full
// retail files; WXL_DB2_STOCK_DBC: the client's .dbc copies (optional). Skipped without the first two.

#include "LiquidFixture.hpp"
#include "tables/LiquidTables.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

namespace
{
    using namespace test;
    using wxl_db2::client::LiquidMaterialRec;
    using wxl_db2::client::LiquidTypeRec;
    namespace tables = wxl_db2::tables;
    namespace fs = std::filesystem;

    std::vector<uint8_t> Read(const fs::path& p)
    {
        std::ifstream in(p, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    template <class T>
    auto Row(const T& t, int32_t id)
    {
        const auto& d = t.db;
        return id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
    }

    /// Two records equal field by field, strings by content.
    bool SameRecord(const LiquidTypeRec& a, const LiquidTypeRec& b, std::string& why)
    {
        const auto* x = reinterpret_cast<const uint8_t*>(&a);
        const auto* y = reinterpret_cast<const uint8_t*>(&b);
        for (size_t at = 0; at < sizeof a; at += 4)
        {
            if (IsString<LiquidTypeRec>(at))
            {
                const char *s, *t;
                std::memcpy(&s, x + at, 4), std::memcpy(&t, y + at, 4);
                if (std::strcmp(s ? s : "", t ? t : ""))
                    return why = "text at +" + std::to_string(at), false;
            }
            else if (std::memcmp(x + at, y + at, 4))
            {
                float f, g;
                std::memcpy(&f, x + at, 4), std::memcpy(&g, y + at, 4);
                return why = "value at +" + std::to_string(at) + " (" + std::to_string(f) + " / " + std::to_string(g) + ")", false;
            }
        }
        return true;
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* exportDir = std::getenv("WXL_DB2_EXPORT_DIR");
    const char* referenceDir = std::getenv("WXL_DB2_REFERENCE_DIR");
    std::string why;
    if (!exe || !exportDir || !*exportDir || !referenceDir || !*referenceDir || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: needs Wow.exe, WXL_DB2_EXPORT_DIR and WXL_DB2_REFERENCE_DIR\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    constexpr const char* kType = "dbfilesclient\\liquidtype.db2";
    constexpr const char* kMaterial = "dbfilesclient\\liquidmaterial.db2";

    // The reduced export alone.
    files::g_files[kType] = Read(fs::path(exportDir) / "liquidtype.db2");
    files::g_files[kMaterial] = Read(fs::path(exportDir) / "liquidmaterial.db2");
    std::unique_ptr<TypeTable> exported(NewType());
    NativeLoad(*exported);
    const tables::Report typeReport = tables::LiquidTypeReport();
    std::unique_ptr<MaterialTable> exportedMaterial(NewMaterial());
    NativeLoad(*exportedMaterial);
    const tables::Report materialReport = tables::LiquidMaterialReport();
    Check(typeReport.outcome == tables::Outcome::Loaded, "the export's LiquidType.db2 loaded natively");
    Check(materialReport.outcome == tables::Outcome::Loaded, "the export's LiquidMaterial.db2 loaded natively");
    std::printf("     export: %u types, %u materials\n", typeReport.rows, materialReport.rows);

    // The full retail files.
    files::g_files[kType] = Read(fs::path(referenceDir) / "liquidtype.db2");
    files::g_files[kMaterial] = Read(fs::path(referenceDir) / "liquidmaterial.db2");
    std::unique_ptr<TypeTable> retail(NewType());
    NativeLoad(*retail);
    Check(tables::LiquidTypeReport().outcome == tables::Outcome::Loaded, "the retail LiquidType.db2 loaded natively");
    std::unique_ptr<MaterialTable> retailMaterial(NewMaterial());
    NativeLoad(*retailMaterial);
    Check(tables::LiquidMaterialReport().outcome == tables::Outcome::Loaded, "the retail LiquidMaterial.db2 loaded natively");

    uint32_t same = 0, rows = 0;
    std::string first;
    for (int32_t id = exported->db.m_minID; id <= exported->db.m_maxID; ++id)
    {
        const LiquidTypeRec* a = Row(*exported, id);
        if (!a)
            continue;
        ++rows;
        const LiquidTypeRec* b = Row(*retail, id);
        std::string reason;
        if (b && SameRecord(*a, *b, reason))
            ++same;
        else if (first.empty())
            first = "type " + std::to_string(id) + (b ? ": " + reason : " is not in the retail file");
    }
    std::printf("     %u of %u exported types equal the retail rows%s%s\n", same, rows, first.empty() ? "" : "; first: ", first.c_str());
    Check(rows == typeReport.rows && same == rows, "every exported liquid type equals the retail row of its id");

    uint32_t materialsSame = 0, materialRows = 0;
    for (int32_t id = exportedMaterial->db.m_minID; id <= exportedMaterial->db.m_maxID; ++id)
    {
        const LiquidMaterialRec* a = Row(*exportedMaterial, id);
        if (!a)
            continue;
        ++materialRows;
        const LiquidMaterialRec* b = Row(*retailMaterial, id);
        materialsSame += b && a->m_lvf == b->m_lvf && a->m_flags == b->m_flags;
    }
    Check(materialRows && materialsSame == materialRows, "every exported liquid material equals the retail row of its id");

    // Beside the client's own .dbc: its ids stay, the export's others are added, every type names a material.
    const char* stockDir = std::getenv("WXL_DB2_STOCK_DBC");
    if (stockDir && *stockDir)
    {
        std::vector<uint8_t> typeDbc, materialDbc;
        for (const auto& entry : fs::directory_iterator(stockDir))
        {
            std::vector<uint8_t> dbc = Read(entry.path());
            uint32_t columns = 0;
            if (dbc.size() >= 20)
                std::memcpy(&columns, dbc.data() + 8, 4);
            if (columns == 45 && dbc.size() > typeDbc.size())
                typeDbc = dbc;
            if (columns == 3 && dbc.size() > materialDbc.size())
                materialDbc = dbc;
        }
        if (!typeDbc.empty() && !materialDbc.empty())
        {
            files::g_files[kType] = Read(fs::path(exportDir) / "liquidtype.db2");
            files::g_files[kMaterial] = Read(fs::path(exportDir) / "liquidmaterial.db2");
            files::g_files["dbfilesclient\\liquidtype.dbc"] = typeDbc;
            files::g_files["dbfilesclient\\liquidmaterial.dbc"] = materialDbc;
            std::unique_ptr<TypeTable> wowType(NewType()), unionType(NewType());
            std::unique_ptr<MaterialTable> wowMaterial(NewMaterial()), unionMaterial(NewMaterial());
            WowLoad(*wowType), WowLoad(*wowMaterial);
            NativeLoad(*unionType);
            NativeLoad(*unionMaterial);
            Check(SameStock(*wowType, *unionType, DbcStrings(typeDbc), why), "union LiquidType: the .dbc's ids as Wow.exe loads them");
            Check(SameStock(*wowMaterial, *unionMaterial, DbcStrings(materialDbc), why),
                  "union LiquidMaterial: the .dbc's ids as Wow.exe loads them");
            uint32_t added = 0, unresolved = 0;
            for (int32_t id = exported->db.m_minID; id <= exported->db.m_maxID; ++id)
            {
                if (!Row(*exported, id))
                    continue;
                const LiquidTypeRec* u = Row(*unionType, id);
                added += u && !Row(*wowType, id);
                unresolved += !u || !Row(*unionMaterial, u->m_materialID);
            }
            std::printf("     union: %u types added to the client's %d, %u without a material\n", added,
                        wowType->db.m_numRecords, unresolved);
            Check(!unresolved, "union: every exported type resolves to a material");
            for (int32_t id : {941, 1219, 1157, 897, 952, 1133})
                if (Row(*exported, id))
                    Check(Row(*unionType, id) != nullptr, ("union: liquid type " + std::to_string(id) + " found").c_str());
        }
    }
    return wxl::stock::Result();
}
