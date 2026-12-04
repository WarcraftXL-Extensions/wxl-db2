// SPDX-License-Identifier: GPL-3.0-or-later
// The weapon enchantment visual tables beside Wow.exe's own code (the stock image), on real files:
//  - each table's replaced load gives Wow.exe's own table from the client's .dbc alone (WXL_ITEM_VISUAL_DBC: the
//    client's DBFilesClient folder) when the data holds no retail table: the client's rows stay as Wow.exe loads them;
//  - beside the retail tables (WXL_ITEM_VISUAL_DIR: a dbfilesclient folder with itemvisuals.db2,
//    spellitemenchantment.db2 and modelfilepath.db2; WXL_ITEM_VISUAL_MODELS: a folder holding the models by their
//    paths) the client's rows of other ids stay, the effect rows follow the client's own, a retail visual replaces
//    the client's (161: one model on attachment 3), an enchantment the client holds takes the retail visual and keeps
//    its name (2443: 0 -> 199), one only retail holds is added with its name and visual (5394, Flames of Ragnaros: 314),
//    and the visuals over the emitter limit are left out (238, Jade Spirit: 20 > 15).
// Skipped (77) without the folders.

#include "LiquidFixture.hpp"
#include "tables/ItemVisualTables.hpp"
#include "tables/TableTexts.hpp"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace test
{
    using namespace wxl_db2::client;
    template <> inline bool IsString<ItemVisualEffectsRec>(size_t at) { return at == 0x4; }
    template <> inline bool IsString<ItemVisualsRec>(size_t) { return false; }
    template <> inline bool IsString<SpellItemEnchantmentRec>(size_t at) { return at == 0x38; }
}

namespace
{
    using namespace test;
    using namespace wxl_db2::client;
    namespace tables = wxl_db2::tables;
    using tables::ItemVisualTable;

    // Load, LoadRecords (the fourth slot of each vtable: ItemVisualEffects 0x00A28140, ItemVisuals 0x00A28168,
    // SpellItemEnchantment 0x00A28B40, each after its dtor and Load), the .dbc.
    struct Spec
    {
        ItemVisualTable table;
        uintptr_t load;
        uintptr_t loadRecords;
        const char* dbc;
        const char* name;
    };
    const Spec kSpecs[] = {
        {ItemVisualTable::ItemVisualEffects, 0x00646460, 0x0065FD90, "dbfilesclient\\itemvisualeffects.dbc", "ItemVisualEffects"},
        {ItemVisualTable::ItemVisuals, 0x006466B0, 0x0065D450, "dbfilesclient\\itemvisuals.dbc", "ItemVisuals"},
        {ItemVisualTable::SpellItemEnchantment, 0x0064F8F0, 0x006602C0, "dbfilesclient\\spellitemenchantment.dbc",
         "SpellItemEnchantment"},
    };

    template <class R>
    using T = test::Table<WowClientDB_ItemVisual<R>>;
    using LoadFn = void(__fastcall*)(WowClientDB_Base*, void*, const char*, int32_t);
    const LoadFn kNatives[] = {&wxl_db2::native::WowClientDB_Common_ItemVisualEffectsRec_Load,
                               &wxl_db2::native::WowClientDB_Common_ItemVisualsRec_Load,
                               &wxl_db2::native::WowClientDB_Common_SpellItemEnchantmentRec_Load};

    template <class Db>
    auto Rec(const Db& d, int32_t id) -> decltype(d.m_records)
    {
        return d.m_recordsById && id >= d.m_minID && id <= d.m_maxID ? d.m_recordsById[id - d.m_minID] : nullptr;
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

    void Log(bool, const char* text) { std::printf("     log: %s\n", text); }

    /// Wow.exe's load of the .dbc alone.
    template <class R>
    void Wow(const Spec& s, std::unique_ptr<T<R>>& wow)
    {
        wow.reset(new T<R>(s.loadRecords));
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(s.load)(&wow->db, nullptr, "test", 1);
    }

    /// The replaced load of the .dbc alone (no retail table), against Wow.exe's table: the same table.
    template <class R>
    void Alone(const Spec& s, const std::vector<uint8_t>& dbc, const std::unique_ptr<T<R>>& wow)
    {
        std::unique_ptr<T<R>> alone(new T<R>(s.loadRecords));
        kNatives[static_cast<size_t>(s.table)](&alone->db, nullptr, "test", 1);
        std::string why;
        Check(Same(*wow, *alone, DbcStrings(dbc), why) && wow->db.m_numRecords > 0,
              (std::string(s.name) + ": without the retail tables the .dbc loads as Wow.exe loads it " + why).c_str());
    }

    /// The client's rows of ids no built row holds, as Wow.exe loaded them.
    template <class R>
    void Kept(const Spec& s, const T<R>& wow, const T<R>& joined)
    {
        const tables::Report& r = tables::ItemVisualTableReport(s.table);
        size_t same = 0, other = 0;
        for (int32_t i = 0; i < wow.db.m_numRecords; ++i)
        {
            const R& own = wow.db.m_records[i];
            const R* now = Rec(joined.db, own.m_id);
            if (!now || now >= joined.db.m_records + r.stockRows)
                continue;
            bool equal = true;
            for (size_t at = 0; at < sizeof(R); at += 4)
            {
                if (IsString<R>(at))
                {
                    const char* a = *reinterpret_cast<const char* const*>(reinterpret_cast<const uint8_t*>(&own) + at);
                    const char* b = *reinterpret_cast<const char* const*>(reinterpret_cast<const uint8_t*>(now) + at);
                    equal = equal && a && b && std::string(a) == b;
                    continue;
                }
                uint32_t u, v;
                std::memcpy(&u, reinterpret_cast<const uint8_t*>(&own) + at, 4);
                std::memcpy(&v, reinterpret_cast<const uint8_t*>(now) + at, 4);
                equal = equal && u == v;
            }
            ++(equal ? same : other);
        }
        Check(r.outcome == tables::Outcome::Loaded && other == 0 && same == r.stockRows &&
                  r.stockRows + r.replacedRows == uint32_t(wow.db.m_numRecords),
              (std::string(s.name) + ": the client's rows of other ids stay as Wow.exe loads them").c_str());
        std::printf("     %s: %u retail rows, %u rows of the .dbc replaced, %u kept (Wow.exe %d)\n", s.name, r.addedRows,
                    r.replacedRows, r.stockRows, wow.db.m_numRecords);
    }

    void Run(const char* dbcDir, const char* db2Dir, const char* models)
    {
        files::g_files.clear();
        std::vector<uint8_t> dbcs[3];
        for (int i = 0; i < 3; ++i)
        {
            dbcs[i] = FileIn(dbcDir, std::filesystem::path(kSpecs[i].dbc).filename().string());
            files::g_files[kSpecs[i].dbc] = dbcs[i];
        }
        tables::SetItemVisualLog(&Log);

        // Wow.exe's tables from the .dbc alone.
        tables::SetRetailItemVisuals(true, 15);
        tables::ResetItemVisuals();
        std::unique_ptr<T<ItemVisualEffectsRec>> wowEffects;
        std::unique_ptr<T<ItemVisualsRec>> wowVisuals;
        std::unique_ptr<T<SpellItemEnchantmentRec>> wowEnchantments;
        Wow(kSpecs[0], wowEffects);
        Wow(kSpecs[1], wowVisuals);
        Wow(kSpecs[2], wowEnchantments);

        // Beside the retail tables and models.
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(db2Dir, ec))
            files::g_files["dbfilesclient\\" + Lower(e.path().filename().string())] = ReadFile(e.path());
        files::g_folders = {models};
        tables::ResetItemVisuals();
        auto effects = std::make_unique<T<ItemVisualEffectsRec>>(kSpecs[0].loadRecords);
        auto visuals = std::make_unique<T<ItemVisualsRec>>(kSpecs[1].loadRecords);
        auto enchantments = std::make_unique<T<SpellItemEnchantmentRec>>(kSpecs[2].loadRecords);
        kNatives[0](&effects->db, nullptr, "test", 1);
        kNatives[1](&visuals->db, nullptr, "test", 1);
        kNatives[2](&enchantments->db, nullptr, "test", 1);
        Kept(kSpecs[0], *wowEffects, *effects);
        Kept(kSpecs[1], *wowVisuals, *visuals);
        Kept(kSpecs[2], *wowEnchantments, *enchantments);

        const int32_t first = wowEffects->db.m_maxID + 1;
        const ItemVisualsRec* v161 = Rec(visuals->db, 161);
        const ItemVisualEffectsRec* e161 = v161 ? Rec(effects->db, v161->m_slot[3]) : nullptr;
        Check(v161 && v161->m_slot[0] == 0 && v161->m_slot[1] == 0 && v161->m_slot[2] == 0 && v161->m_slot[4] == 0 && e161 &&
                  e161->m_id >= first && e161->m_model && std::string(tables::TextOf(e161->m_model)).ends_with(".m2"),
              "ItemVisuals: 161 is the retail row (one model on attachment 3, an effect row made after the client's own)");
        if (e161)
            std::printf("     161 slot 3 -> ItemVisualEffects %d: %s (the client's own end at %d)\n", e161->m_id,
                        tables::TextOf(e161->m_model), first - 1);
        const ItemVisualsRec* v155 = Rec(visuals->db, 155);
        const ItemVisualEffectsRec* e155 = v155 ? Rec(effects->db, v155->m_slot[0]) : nullptr;
        Check(e155 && std::string(tables::TextOf(e155->m_model)) == "spells\\enchantments\\mongooseglow_high.m2",
              "ItemVisuals: 155 (Mongoose) names the retail mongooseglow_high.m2");
        Check(!Rec(visuals->db, 238), "ItemVisuals: 238 (Jade Spirit, 20 emitters) left out under the limit of 15");
        const SpellItemEnchantmentRec* own = Rec(wowEnchantments->db, 2443);
        const SpellItemEnchantmentRec* e2443 = Rec(enchantments->db, 2443);
        Check(own && e2443 && own->m_itemVisual == 0 && e2443->m_itemVisual == 199 && std::string(tables::TextOf(e2443->m_name)) == tables::TextOf(own->m_name) &&
                  e2443->m_effectArg[0] == own->m_effectArg[0],
              "SpellItemEnchantment: 2443 takes the retail visual 199, keeps the client's name and effects");
        const SpellItemEnchantmentRec* e3731 = Rec(enchantments->db, 3731);
        Check(e3731 && e3731->m_itemVisual == 0, "SpellItemEnchantment: 3731 (Titanium Weapon Chain) takes retail's no visual");
        const SpellItemEnchantmentRec* rag = Rec(enchantments->db, 5394);
        Check(!Rec(wowEnchantments->db, 5394) && rag && rag->m_itemVisual == 314 && rag->m_name && *tables::TextOf(rag->m_name) &&
                  rag->m_effect[0] == 0 && rag->m_conditionID == 0,
              "SpellItemEnchantment: 5394 (an id only retail holds) added with its name and visual 314 alone");
        if (rag)
            std::printf("     5394: \"%s\", visual %d\n", tables::TextOf(rag->m_name), rag->m_itemVisual);
        const SpellItemEnchantmentRec* mongoose = Rec(enchantments->db, 2673);
        Check(mongoose && mongoose->m_itemVisual == 155, "SpellItemEnchantment: 2673 (Mongoose) keeps 155");
        files::g_folders.clear();

        // The retail tables absent from the data: the .dbc alone. Last, because the catalogue keeps a table it could not
        // read refused for the process.
        files::g_files.erase("dbfilesclient\\itemvisuals.db2");
        files::g_files.erase("dbfilesclient\\spellitemenchantment.db2");
        tables::ResetItemVisuals();
        Alone(kSpecs[0], dbcs[0], wowEffects);
        Alone(kSpecs[1], dbcs[1], wowVisuals);
        Alone(kSpecs[2], dbcs[2], wowEnchantments);
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dbcDir = std::getenv("WXL_ITEM_VISUAL_DBC");
    const char* db2Dir = std::getenv("WXL_ITEM_VISUAL_DIR");
    const char* models = std::getenv("WXL_ITEM_VISUAL_MODELS");
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    if (!dbcDir || !*dbcDir || !db2Dir || !*db2Dir || !models || !*models ||
        FileIn(dbcDir, "itemvisuals.dbc").empty() || FileIn(db2Dir, "itemvisuals.db2").empty())
    {
        std::printf("skipped: set WXL_ITEM_VISUAL_DBC (the client's .dbc files), WXL_ITEM_VISUAL_DIR (a dbfilesclient "
                    "folder) and WXL_ITEM_VISUAL_MODELS (the models by path)\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    Run(dbcDir, db2Dir, models);
    return wxl::stock::Result();
}
