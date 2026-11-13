// SPDX-License-Identifier: GPL-3.0-or-later
// How long each table takes to load, on the stock image with real files, and what each load serves:
//  - every client table the extension's loads replace (the liquid, ground effect, sound, display, ChrRaces, spell visual,
//    weapon enchantment visual and ParticleColor tables), its .dbc read by Wow.exe's own LoadRecords and its retail rows
//    joined, timed whole, then digested (rows, id range, records with texts by content, index) to compare two builds;
//  - the services' one-time tables (lighting, appearance, TextureFileData, ModelFileData, sound kits), timed whole;
//  - every DB2 of the folder decoded whole by the services' decoder (all its columns), timed.
// Each table the services' decoder reads gives its own line (read, decoded), as in the game's log.
// WXL_DB2_TIMES_DBC: folders of the client's .dbc files separated by '|', the first holding a file wins (patch-data's
// DBFilesClient, then the client's own); WXL_DB2_TIMES_DIR: the deployment's dbfilesclient folder. The files are read
// into memory first: a "read" is a copy, the archives' cost is the game's log's. WXL_DB2_TIMES_OUT: a file for the
// digest lines. Skipped (77) without them.

#include "LiquidFixture.hpp"
#include "decode/Stopwatch.hpp"
#include "decode/Wdc5Table.hpp"
#include "native/Natives.hpp"
#include "schemas/appearance/AppearanceTables.hpp"
#include "schemas/fdid/FdidResolver.hpp"
#include "schemas/light/LightTables.hpp"
#include "schemas/model/ModelStore.hpp"
#include "schemas/sound/SoundKits.hpp"
#include "table/Db2Table.hpp"
#include "tables/ItemVisualTables.hpp"
#include "tables/NativeTable.hpp"
#include "tables/ParticleColorTables.hpp"
#include "tables/RaceClassTables.hpp"
#include "tables/RaceTables.hpp"
#include "tables/SpellVisualTables.hpp"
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

#include "wxl/offsets/WowClientDB.hpp"

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    namespace files = wxl_db2::stockfiles;
    namespace tables = wxl_db2::tables;
    using wxl_db2::Stopwatch;

    std::string g_digest;
    double g_loadsMs = 0;

    void Print(bool, const char* text) { std::printf("     %s\n", text); }

    void PrintTime(const wxl_db2::LoadTime& t)
    {
        std::printf("     time: %.*s: read in %.2f ms, decoded in %.2f ms (%zu rows, %zu bytes)%s\n", int(t.path.size()),
                    t.path.data(), t.readMs, t.decodeMs, t.rows, t.fileBytes, t.loaded ? "" : ", not loaded");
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

    /// A WowClientDB<T> as the client's static constructor leaves it, its LoadRecords Wow.exe's (one layout, 0x24 bytes).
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

    using NativeLoad = void(__fastcall*)(void*, void*, const char*, int32_t);

    struct Load
    {
        const char* name;
        uintptr_t loadRecords;
        NativeLoad load;
        uint32_t recordSize;
        std::vector<uint16_t> texts;   // the record's string fields: digested by content
    };

    template <class F>
    NativeLoad As(F f)
    {
        return reinterpret_cast<NativeLoad>(f);
    }

    /// One replaced load, timed whole, and the digest of what the client's table then holds.
    void Run(const Load& l)
    {
        Holder t(l.loadRecords);
        const Stopwatch watch;
        l.load(&t.db, nullptr, "times", 1);
        const double ms = watch.Ms();
        g_loadsMs += ms;
        Fnv f;
        f.U32(t.db.loaded), f.U32(t.db.numRecords), f.U32(t.db.minID), f.U32(t.db.maxID);
        if (t.db.loaded && t.db.records)
        {
            for (int32_t r = 0; r < t.db.numRecords; ++r)
            {
                const uint8_t* rec = t.db.records + size_t(r) * l.recordSize;
                for (uint32_t at = 0; at < l.recordSize; at += 4)
                    if (std::find(l.texts.begin(), l.texts.end(), at) != l.texts.end())
                    {
                        const char* s = *reinterpret_cast<const char* const*>(rec + at);
                        f.Bytes(s ? s : "(null)", s ? std::strlen(s) + 1 : 7);
                    }
                    else
                        f.Bytes(rec + at, std::min<uint32_t>(4, l.recordSize - at));
            }
            for (int32_t i = 0; t.db.byId && i <= t.db.maxID - t.db.minID; ++i)
                f.U32(t.db.byId[i] ? uint32_t((t.db.byId[i] - t.db.records) / l.recordSize) : 0xFFFFFFFFu);
        }
        char line[256];
        std::snprintf(line, sizeof line, "table %-26s rows %6d ids %7d..%-7d digest %016llx", l.name, t.db.numRecords,
                      t.db.minID, t.db.maxID, static_cast<unsigned long long>(f.h));
        std::printf("%s; took %.2f ms\n", line, ms);
        g_digest += line;
        g_digest += '\n';
    }

    template <class F>
    void Service(const char* name, F&& f)
    {
        const Stopwatch watch;
        const bool ok = f();
        std::printf("service %-22s took %.2f ms%s\n", name, watch.Ms(), ok ? "" : " (not loaded)");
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
        namespace off = wxl::offsets;
        namespace n = wxl_db2::native;
        // LoadRecords: TableDigest.cpp, DisplayStockTest.cpp, SpellVisualStockTest.cpp, ItemVisualStockTest.cpp,
        // ParticleColorStockTest.cpp. Texts: the bindings' string and file name fields (byte offsets in the record).
        namespace b = wxl_db2::bindings;
        const auto texts = [](const tables::TableBinding& binding) {
            std::vector<uint16_t> out;
            for (const tables::Bound& x : binding.bound)
                if (tables::IsText(x.kind) && std::find(out.begin(), out.end(), x.offset) == out.end())
                    out.push_back(x.offset);
            return out;
        };
        const auto bound = [&](const char* name, uintptr_t loadRecords, NativeLoad load, const tables::TableBinding& binding) {
            return Load{name, loadRecords, load, binding.recordSize, texts(binding)};
        };
        const Load loads[] = {
            // ChrRaces before the display tables, as StaticDBLoadAll 0x006337D0 loads them (RaceRecords.hpp: 0x54 bytes).
            {"ChrRaces", off::WowClientDB_ChrRacesRec::LoadRecords, As(&n::WowClientDB_Common_ChrRacesRec_Load), 0x54,
             {0x18, 0x2C, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C}},
            bound("LiquidType", off::WowClientDB_LiquidTypeRec::LoadRecords, As(&n::WowClientDB_Common_LiquidTypeRec_Load),
                  b::kLiquidType),
            bound("LiquidMaterial", off::WowClientDB_LiquidMaterialRec::LoadRecords,
                  As(&n::WowClientDB_Common_LiquidMaterialRec_Load), b::kLiquidMaterial),
            bound("GroundEffectTexture", off::WowClientDB_GroundEffectTextureRec::LoadRecords,
                  As(&n::WowClientDB_Common_GroundEffectTextureRec_Load), b::kGroundEffectTexture),
            bound("GroundEffectDoodad", off::WowClientDB_GroundEffectDoodadRec::LoadRecords,
                  As(&n::WowClientDB_Common_GroundEffectDoodadRec_Load), b::kGroundEffectDoodad),
            bound("ZoneMusic", 0x00662CF0, As(&n::WowClientDB_Common_ZoneMusicRec_Load), b::kZoneMusic),
            bound("SoundAmbience", 0x0065F830, As(&n::WowClientDB_Common_SoundAmbienceRec_Load), b::kSoundAmbience),
            bound("ZoneIntroMusicTable", 0x00662BE0, As(&n::WowClientDB_Common_ZoneIntroMusicTableRec_Load),
                  b::kZoneIntroMusicTable),
            bound("TerrainType", 0x00661560, As(&n::WowClientDB_Common_TerrainTypeRec_Load), b::kTerrainType),
            bound("TerrainTypeSounds", 0x00661680, As(&n::WowClientDB_Common_TerrainTypeSoundsRec_Load),
                  b::kTerrainTypeSounds),
            bound("FootstepTerrainLookup", 0x0065E240, As(&n::WowClientDB_Common_FootstepTerrainLookupRec_Load),
                  b::kFootstepTerrainLookup),
            bound("CreatureDisplayInfo", 0x0065A810, As(&n::WowClientDB_Common_CreatureDisplayInfoRec_Load),
                  b::kCreatureDisplayInfo),
            bound("CreatureDisplayInfoExtra", 0x0065A6C0, As(&n::WowClientDB_Common_CreatureDisplayInfoExtraRec_Load),
                  b::kCreatureDisplayInfoExtra),
            bound("CreatureModelData", 0x0065AA30, As(&n::WowClientDB_Common_CreatureModelDataRec_Load),
                  b::kCreatureModelData),
            bound("GameObjectDisplayInfo", 0x0065BE50, As(&n::WowClientDB_Common_GameObjectDisplayInfoRec_Load),
                  b::kGameObjectDisplayInfo),
            bound("Emotes", 0x0065A4A0, As(&n::WowClientDB_Common_EmotesRec_Load), b::kEmotes),
            // SpellVisualRecords.hpp, ItemVisualRecords.hpp, ParticleColorRecords.hpp: sizes and texts.
            {"SpellVisual", 0x00660E30, As(&n::WowClientDB_Common_SpellVisualRec_Load), 0x80, {}},
            {"SpellVisualKit", 0x00660D00, As(&n::WowClientDB_Common_SpellVisualKitRec_Load), 0x98, {}},
            {"SpellVisualEffectName", 0x00660BF0, As(&n::WowClientDB_Common_SpellVisualEffectNameRec_Load), 0x1C,
             {0x4, 0x8}},
            {"SpellVisualKitModelAttach", 0x006626F0, As(&n::WowClientDB_Common_SpellVisualKitModelAttachRec_Load), 0x28,
             {}},
            {"ItemVisualEffects", 0x0065FD90, As(&n::WowClientDB_Common_ItemVisualEffectsRec_Load), 0x8, {0x4}},
            {"ItemVisuals", 0x0065D450, As(&n::WowClientDB_Common_ItemVisualsRec_Load), 0x18, {}},
            {"SpellItemEnchantment", 0x006602C0, As(&n::WowClientDB_Common_SpellItemEnchantmentRec_Load), 0x58, {0x38}},
            {"ParticleColor", 0x0065E820, As(&n::WowClientDB_Common_ParticleColorRec_Load), 0x28, {}},
        };
        for (const Load& l : loads)
            Run(l);
        std::printf("replaced loads: %.2f ms in all\n", g_loadsMs);
    }

    void Services()
    {
        namespace w = wxl_db2;
        Service("lighting", [] { return w::light::LoadedTables() != nullptr; });
        Service("TextureFileData", [] {
            w::fdid::ResolveMaterialTexture(0, 0);
            return true;
        });
        Service("ModelFileData", [] { return w::model::Status().loaded; });
        Service("appearance", [] { return w::appearance::LoadedTables() != nullptr; });
        Service("sound kits", [] { return w::sound::KitsLoaded(); });
    }

    /// Every DB2 of the folder, whole (each column, as a caller of wxl.db2 that declares them all reads it).
    void Db2Files(const char* dir)
    {
        namespace wdc5 = wxl_db2::wdc5;
        std::vector<std::filesystem::path> list;
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec))
            if (Lower(e.path().extension().string()) == ".db2")
                list.push_back(e.path());
        std::sort(list.begin(), list.end());
        double all = 0;
        for (const auto& p : list)
        {
            const std::vector<uint8_t> bytes = ReadFile(p);
            std::vector<wdc5::FieldShape> shapes;
            std::string why;
            wdc5::Table t;
            const Stopwatch watch;
            const bool ok = wdc5::Table::DiscoverShapes(bytes.data(), bytes.size(), shapes, &why) &&
                            t.Load(bytes.data(), bytes.size(), shapes, 0, &why);
            const double ms = watch.Ms();
            all += ms;
            std::printf("decode %-38s %9zu bytes %7zu rows %8.2f ms%s%s\n", Lower(p.filename().string()).c_str(), bytes.size(),
                        ok ? t.Rows().size() : size_t(0), ms, ok ? "" : " not decoded: ", ok ? "" : why.c_str());
        }
        std::printf("decode: %zu files, %.2f ms in all\n", list.size(), all);
    }

    std::vector<std::string> Split(const char* text)
    {
        std::vector<std::string> out;
        std::string s(text);
        for (size_t from = 0; from <= s.size();)
        {
            const size_t bar = std::min(s.find('|', from), s.size());
            if (bar > from)
                out.push_back(s.substr(from, bar - from));
            from = bar + 1;
        }
        return out;
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dbcDirs = std::getenv("WXL_DB2_TIMES_DBC");
    const char* db2Dir = std::getenv("WXL_DB2_TIMES_DIR");
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    if (!dbcDirs || !*dbcDirs || !db2Dir || !*db2Dir)
    {
        std::printf("skipped: set WXL_DB2_TIMES_DBC (folders of the client's .dbc files, '|' between them) and "
                    "WXL_DB2_TIMES_DIR (the deployment's dbfilesclient folder)\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    files::g_files.clear();
    std::error_code ec;
    // The first folder holding a file wins: the later ones are read first and overwritten.
    std::vector<std::string> folders = Split(dbcDirs);
    folders.insert(folders.begin(), db2Dir);
    for (auto it = folders.rbegin(); it != folders.rend(); ++it)
        for (const auto& e : std::filesystem::directory_iterator(*it, ec))
            if (e.is_regular_file())
                files::g_files["dbfilesclient\\" + Lower(e.path().filename().string())] = ReadFile(e.path());

    wxl_db2::SetLoadTimeLog(&PrintTime);
    tables::SetLog(&Print);
    tables::SetJoinLog(&Print);
    tables::SetRetailRaces(true, true);
    tables::SetRaceLog(&Print);
    tables::SetRetailRaceClasses(true);
    tables::SetRaceClassLog(&Print);
    tables::SetRetailSpellVisuals(true);
    tables::SetSpellVisualLog(&Print);
    tables::SetRetailItemVisuals(true, 15);
    tables::SetItemVisualLog(&Print);
    tables::SetRetailParticleColors(true);
    tables::SetParticleColorLog(&Print);

    ClientTables();
    Services();
    Db2Files(db2Dir);
    if (const char* out = std::getenv("WXL_DB2_TIMES_OUT"); out && *out)
        std::ofstream(out, std::ios::binary) << g_digest;
    return 0;
}
