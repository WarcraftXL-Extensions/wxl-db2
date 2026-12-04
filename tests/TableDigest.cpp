// SPDX-License-Identifier: GPL-3.0-or-later
// What the extension serves, as a digest to compare two builds: every client table its loads replace (LiquidType,
// LiquidMaterial, GroundEffectTexture, GroundEffectDoodad, the six sound tables, the five display tables, and, where
// this build replaces them, the four spell visual tables; else Wow.exe's own load of them), loaded on the stock image
// from the same files, each as its row count, id range and a hash of its records (texts by their content) and index;
// then every DB2 of the folder as the services decode it (rows, ids, relationship keys, every field's values).
// WXL_DB2_DIGEST_DBC: the client's .dbc files; WXL_DB2_DIGEST_DIR: an export's dbfilesclient folder; the digest goes
// to stdout (and WXL_DB2_DIGEST_OUT when set). Skipped (77) without them.

#include "LiquidFixture.hpp"
#include "decode/Wdc5Table.hpp"
#include "tables/DisplayTables.hpp"
#include "tables/GroundEffectTables.hpp"
#include "tables/LiquidTables.hpp"
#include "tables/SoundTables.hpp"
#include "tables/gen/CreatureDisplayInfoBinding.gen.hpp"
#include "tables/gen/CreatureDisplayInfoExtraBinding.gen.hpp"
#include "tables/gen/CreatureModelDataBinding.gen.hpp"
#include "tables/gen/EmotesBinding.gen.hpp"
#include "tables/gen/FootstepTerrainLookupBinding.gen.hpp"
#include "tables/gen/GameObjectDisplayInfoBinding.gen.hpp"
#include "tables/gen/GroundEffectDoodadBinding.gen.hpp"
#include "tables/gen/GroundEffectTextureBinding.gen.hpp"
#include "tables/gen/LiquidMaterialBinding.gen.hpp"
#include "tables/gen/LiquidTypeBinding.gen.hpp"
#include "tables/gen/SoundAmbienceBinding.gen.hpp"
#include "tables/gen/TerrainTypeBinding.gen.hpp"
#include "tables/gen/TerrainTypeSoundsBinding.gen.hpp"
#include "tables/gen/ZoneIntroMusicTableBinding.gen.hpp"
#include "tables/gen/ZoneMusicBinding.gen.hpp"
#if __has_include("tables/SpellVisualTables.hpp")
#include "tables/SpellVisualTables.hpp"
#define WXL_DB2_DIGEST_SPELL_VISUALS 1
#endif

#include <algorithm>
#include <cstdarg>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    namespace files = wxl_db2::stockfiles;
    namespace tables = wxl_db2::tables;
    namespace b = wxl_db2::bindings;

    std::string g_out;

    void Line(const char* fmt, ...)
    {
        char text[512];
        va_list a;
        va_start(a, fmt);
        std::vsnprintf(text, sizeof text, fmt, a);
        va_end(a);
        std::printf("%s\n", text);
        g_out += text;
        g_out += '\n';
    }

    struct Fnv
    {
        uint64_t h = 1469598103934665603ull;
        void Bytes(const void* p, size_t n)
        {
            for (size_t i = 0; i < n; ++i)
                h = (h ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull;
        }
        void U32(uint32_t v) { Bytes(&v, 4); }
    };

    /// A WowClientDB<T> as the client's static constructor leaves it, its LoadRecords Wow.exe's (any record type: one
    /// layout, 0x24 bytes).
    struct Holder
    {
        void* slots[8] = {};
        struct
        {
            void* const* vftable;
            int32_t loaded, numRecords, maxID, minID;
            const char* strings;
            void* part;
            uint8_t* records;
            uint8_t** byId;
        } db{};
        explicit Holder(uintptr_t loadRecords)
        {
            slots[3] = reinterpret_cast<void*>(loadRecords);
            db.vftable = slots;
            db.maxID = -1;
            db.minID = 0xFFFFFFF;
        }
    };
    static_assert(sizeof(Holder::db) == 0x24);

    std::vector<uint16_t> TextsOf(const tables::TableBinding& binding)
    {
        std::vector<uint16_t> out;
        for (const tables::Bound& x : binding.bound)
            if (tables::IsText(x.kind) && std::find(out.begin(), out.end(), x.offset) == out.end())
                out.push_back(x.offset);
        return out;
    }

    /// The table's digest line: rows, id range, the records (texts by content) and the index (record of each id).
    void Digest(const char* name, const Holder& t, uint32_t recordSize, const std::vector<uint16_t>& texts)
    {
        Fnv f;
        f.U32(t.db.loaded), f.U32(t.db.numRecords), f.U32(t.db.minID), f.U32(t.db.maxID);
        if (t.db.loaded && t.db.records)
        {
            for (int32_t r = 0; r < t.db.numRecords; ++r)
            {
                const uint8_t* rec = t.db.records + size_t(r) * recordSize;
                for (uint32_t at = 0; at < recordSize; at += 4)
                {
                    if (std::find(texts.begin(), texts.end(), at) != texts.end())
                    {
                        const char* s = *reinterpret_cast<const char* const*>(rec + at);
                        f.Bytes(s ? s : "(null)", s ? std::strlen(s) + 1 : 7);
                    }
                    else
                        f.Bytes(rec + at, std::min<uint32_t>(4, recordSize - at));
                }
            }
            for (int32_t i = 0; t.db.byId && i <= t.db.maxID - t.db.minID; ++i)
                f.U32(t.db.byId[i] ? uint32_t((t.db.byId[i] - t.db.records) / recordSize) : 0xFFFFFFFFu);
        }
        Line("table %-28s loaded %d rows %7d ids %7d..%-7d digest %016llx", name, t.db.loaded, t.db.numRecords,
             t.db.minID, t.db.maxID, static_cast<unsigned long long>(f.h));
    }

    using LoadFn = std::function<void(void*)>;

    void Table(const char* name, uintptr_t loadRecords, uint32_t recordSize, const std::vector<uint16_t>& texts,
               const LoadFn& load)
    {
        Holder t(loadRecords);
        load(&t.db);
        Digest(name, t, recordSize, texts);
    }

    LoadFn Wow(uintptr_t load)
    {
        return [load](void* db) { reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(load)(db, nullptr, "digest", 1); };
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

    void ClientTables()
    {
        using tables::SoundTable;
        using tables::DisplayTable;
        namespace off = wxl::offsets;
        Table("LiquidType", off::WowClientDB_LiquidTypeRec::LoadRecords, b::kLiquidType.recordSize, TextsOf(b::kLiquidType),
              [](void* db) { tables::LoadLiquidTypeTable(db, "digest", 1); });
        Table("LiquidMaterial", off::WowClientDB_LiquidMaterialRec::LoadRecords, b::kLiquidMaterial.recordSize,
              TextsOf(b::kLiquidMaterial), [](void* db) { tables::LoadLiquidMaterialTable(db, "digest", 1); });
        Table("GroundEffectTexture", off::WowClientDB_GroundEffectTextureRec::LoadRecords, b::kGroundEffectTexture.recordSize,
              TextsOf(b::kGroundEffectTexture), [](void* db) { tables::LoadGroundEffectTextureTable(db, "digest", 1); });
        Table("GroundEffectDoodad", off::WowClientDB_GroundEffectDoodadRec::LoadRecords, b::kGroundEffectDoodad.recordSize,
              TextsOf(b::kGroundEffectDoodad), [](void* db) { tables::LoadGroundEffectDoodadTable(db, "digest", 1); });

        // LoadRecords of the sound and display tables: SoundStockTest.cpp, DisplayStockTest.cpp.
        struct Sound
        {
            SoundTable table;
            uintptr_t loadRecords;
            const tables::TableBinding* binding;
        };
        const Sound sounds[] = {
            {SoundTable::ZoneMusic, 0x00662CF0, &b::kZoneMusic},
            {SoundTable::SoundAmbience, 0x0065F830, &b::kSoundAmbience},
            {SoundTable::ZoneIntroMusicTable, 0x00662BE0, &b::kZoneIntroMusicTable},
            {SoundTable::TerrainType, 0x00661560, &b::kTerrainType},
            {SoundTable::TerrainTypeSounds, 0x00661680, &b::kTerrainTypeSounds},
            {SoundTable::FootstepTerrainLookup, 0x0065E240, &b::kFootstepTerrainLookup},
        };
        for (const Sound& s : sounds)
            Table(s.binding->table, s.loadRecords, s.binding->recordSize, TextsOf(*s.binding),
                  [&](void* db) { tables::LoadSoundTable(s.table, db, "digest", 1); });
        struct Display
        {
            DisplayTable table;
            uintptr_t loadRecords;
            const tables::TableBinding* binding;
        };
        const Display displays[] = {
            {DisplayTable::CreatureDisplayInfo, 0x0065A810, &b::kCreatureDisplayInfo},
            {DisplayTable::CreatureDisplayInfoExtra, 0x0065A6C0, &b::kCreatureDisplayInfoExtra},
            {DisplayTable::CreatureModelData, 0x0065AA30, &b::kCreatureModelData},
            {DisplayTable::GameObjectDisplayInfo, 0x0065BE50, &b::kGameObjectDisplayInfo},
            {DisplayTable::Emotes, 0x0065A4A0, &b::kEmotes},
        };
        for (const Display& d : displays)
            Table(d.binding->table, d.loadRecords, d.binding->recordSize, TextsOf(*d.binding),
                  [&](void* db) { tables::LoadDisplayTable(d.table, db, "digest", 1); });

        // The spell visual tables: Load, LoadRecords (vtables 0x00A28D68.., SpellVisualStockTest.cpp), record size,
        // texts (SpellVisualEffectName's name and path).
        struct Visual
        {
            const char* name;
            uintptr_t load, loadRecords;
            uint32_t recordSize;
            std::vector<uint16_t> texts;
        };
        const Visual visuals[] = {
            {"SpellVisual", 0x006519A0, 0x00660E30, 0x80, {}},
            {"SpellVisualKit", 0x006512A0, 0x00660D00, 0x98, {}},
            {"SpellVisualEffectName", 0x00651050, 0x00660BF0, 0x1C, {4, 8}},
            {"SpellVisualKitModelAttach", 0x00651750, 0x006626F0, 0x28, {}},
        };
#ifdef WXL_DB2_DIGEST_SPELL_VISUALS
        using NativeLoad = void(__fastcall*)(wxl_db2::client::WowClientDB_Base*, void*, const char*, int32_t);
        const NativeLoad natives[] = {&wxl_db2::native::WowClientDB_Common_SpellVisualRec_Load,
                                      &wxl_db2::native::WowClientDB_Common_SpellVisualKitRec_Load,
                                      &wxl_db2::native::WowClientDB_Common_SpellVisualEffectNameRec_Load,
                                      &wxl_db2::native::WowClientDB_Common_SpellVisualKitModelAttachRec_Load};
        Line("spell visual tables: this build's loads");
        for (size_t i = 0; i < 4; ++i)
            Table(visuals[i].name, visuals[i].loadRecords, visuals[i].recordSize, visuals[i].texts, [&](void* db) {
                natives[i](static_cast<wxl_db2::client::WowClientDB_Base*>(db), nullptr, "digest", 1);
            });
#else
        Line("spell visual tables: Wow.exe's own loads (this build does not replace them)");
        for (const Visual& v : visuals)
            Table(v.name, v.loadRecords, v.recordSize, v.texts, Wow(v.load));
#endif
    }

    void Db2Files(const char* dir)
    {
        namespace wdc5 = wxl_db2::wdc5;
        std::vector<std::filesystem::path> list;
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (Lower(e.path().extension().string()) == ".db2")
                list.push_back(e.path());
        std::sort(list.begin(), list.end());
        for (const auto& p : list)
        {
            const std::vector<uint8_t> bytes = ReadFile(p);
            std::vector<wdc5::FieldShape> shapes;
            std::string why;
            wdc5::Table t;
            if (!wdc5::Table::DiscoverShapes(bytes.data(), bytes.size(), shapes, &why) ||
                !t.Load(bytes.data(), bytes.size(), shapes, 0, &why))
            {
                Line("db2   %-40s not decoded: %s", Lower(p.filename().string()).c_str(), why.c_str());
                continue;
            }
            Fnv f;
            for (const wdc5::Row& r : t.Rows())
            {
                f.U32(r.id), f.U32(r.parentId);
                for (size_t field = 0; field < shapes.size(); ++field)
                    for (size_t e = 0; e < t.ElementCount(field); ++e)
                        f.U32(t.Value(r, field, e));
            }
            Line("db2   %-40s rows %7zu digest %016llx", Lower(p.filename().string()).c_str(), t.Rows().size(),
                 static_cast<unsigned long long>(f.h));
        }
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dbcDir = std::getenv("WXL_DB2_DIGEST_DBC");
    const char* db2Dir = std::getenv("WXL_DB2_DIGEST_DIR");
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    if (!dbcDir || !*dbcDir || !db2Dir || !*db2Dir)
    {
        std::printf("skipped: set WXL_DB2_DIGEST_DBC (the client's .dbc files) and WXL_DB2_DIGEST_DIR (an export's "
                    "dbfilesclient folder)\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    files::g_files.clear();
    std::error_code ec;
    for (const char* dir : {dbcDir, db2Dir})
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (e.is_regular_file())
                files::g_files["dbfilesclient\\" + Lower(e.path().filename().string())] = ReadFile(e.path());
    ClientTables();
    Db2Files(db2Dir);
    if (const char* out = std::getenv("WXL_DB2_DIGEST_OUT"); out && *out)
        std::ofstream(out, std::ios::binary) << g_out;
    return 0;
}
