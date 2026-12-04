// SPDX-License-Identifier: GPL-3.0-or-later
// The spell visual tables beside Wow.exe's own code (the stock image), on real files:
//  - each table's replaced load gives Wow.exe's own table from the client's .dbc alone (WXL_DB2_VISUAL_DBC: the client's
//    DBFilesClient folder, its SpellVisual*.dbc), and beside the retail tables (WXL_DB2_VISUAL_DIR: an export's
//    dbfilesclient folder with the seven spell visual tables and ModelFilePath) keeps the client's rows of other ids as
//    Wow.exe loads them and puts the retail rows in place of the client's of their ids;
//  - the retail rows hold what the client reads: a visual's kit of each moment (155805: precast 358, cast 112444,
//    state 226438, state done 112445), a kit's animation and sound, its model attach rows (the client's rows of a retail
//    kit left out), an effect name's model path and the client's own name for an id it holds ("HARDCODED Mount Poof");
//    the paths are checked only when the folder holds ModelFilePath (retail names no model by path);
//  - Wow.exe's own SpellVisualsInitializeModelAttachLookup (0x007FBE90), run on the joined tables laid at the client's
//    globals, lists each retail kit's model attaches (SpellVisualsGetModelAttachRecCount 0x007FA9F0).
// Skipped (77) without the two folders.

#include "LiquidFixture.hpp"
#include "tables/SpellVisualTables.hpp"
#include "tables/TableTexts.hpp"

#include "wxl/offsets/WowClientDB.hpp"
#include "wxl/offsets/free/G.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace test
{
    using namespace wxl_db2::client;
    template <> inline bool IsString<SpellVisualRec>(size_t) { return false; }
    template <> inline bool IsString<SpellVisualKitRec>(size_t) { return false; }
    template <> inline bool IsString<SpellVisualEffectNameRec>(size_t at) { return at == 0x4 || at == 0x8; }
    template <> inline bool IsString<SpellVisualKitModelAttachRec>(size_t) { return false; }
}

namespace
{
    using namespace test;
    using namespace wxl_db2::client;
    namespace tables = wxl_db2::tables;
    using tables::SpellVisualTable;

    /// Per table: Wow.exe's Load and LoadRecords (its vtable's fourth slot), the .dbc, the client's global.
    struct Spec
    {
        SpellVisualTable table;
        uintptr_t load;
        uintptr_t loadRecords;
        const char* dbc;
        const char* name;
        uintptr_t global;
    };

    // LoadRecords: SpellVisual 0x00660E30, SpellVisualKit 0x00660D00, SpellVisualEffectName 0x00660BF0 (WowClientDB.hpp);
    // SpellVisualKitModelAttach's is the fourth slot of its vtable 0x00A28D40 (dtor 0x00666F00, Load 0x00651750, then
    // 0x00653A10 and 0x006626F0; SpellVisual's 0x00A28D68 likewise ends in its LoadRecords 0x00660E30).
    Spec kSpecs[] = {
        {SpellVisualTable::SpellVisual, 0x006519A0, 0x00660E30, "dbfilesclient\\spellvisual.dbc", "SpellVisual", 0x00AD4AA8},
        {SpellVisualTable::SpellVisualKit, 0x006512A0, 0x00660D00, "dbfilesclient\\spellvisualkit.dbc", "SpellVisualKit",
         0x00AD4A3C},
        {SpellVisualTable::SpellVisualEffectName, 0x00651050, 0x00660BF0, "dbfilesclient\\spellvisualeffectname.dbc",
         "SpellVisualEffectName", 0x00AD4A18},
        {SpellVisualTable::SpellVisualKitModelAttach, 0x00651750, 0x006626F0, "dbfilesclient\\spellvisualkitmodelattach.dbc",
         "SpellVisualKitModelAttach", 0x00AD4A84},
    };

    template <class R>
    using T = test::Table<WowClientDB_SpellVisual<R>>;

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

    bool Is(const void* a, const char* b) { return a && b && std::string(tables::TextOf(a)) == b; }

    /// Whether the joined effect name `id` is `original` or a copy of it (an attach's scale makes copies: the same model).
    template <class Db>
    bool IsNameOrCopy(const Db& names, int32_t id, int32_t original)
    {
        if (id == original)
            return true;
        const auto* copy = Rec(names, id);
        const auto* first = Rec(names, original);
        return copy && first && first->m_fileName && Is(copy->m_fileName, tables::TextOf(first->m_fileName));
    }
    bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

    // SMemReAlloc in place (flag 0x10, TSGrowableArray's ReallocData): never, so it allocates and copies itself.
    void* __stdcall ReAllocInPlace(void*, size_t, const char*, int32_t, uint32_t) { return nullptr; }

    /// The 0x24 bytes of a WowClientDB<T> past its vtable, laid over the client's global of the table.
    template <class Db>
    void LayAt(uintptr_t global, const Db& db)
    {
        std::memcpy(reinterpret_cast<uint8_t*>(global) + 4, reinterpret_cast<const uint8_t*>(&db) + 4, 0x14);
        std::memcpy(reinterpret_cast<uint8_t*>(global) + 0x1C, reinterpret_cast<const uint8_t*>(&db) + 0x1C, 8);
    }

    template <class R>
    void Case(const Spec& s, const std::vector<uint8_t>& dbc, T<R>& joined, uintptr_t loadRecords)
    {
        std::unique_ptr<T<R>> wow(new T<R>(loadRecords)), alone(new T<R>(loadRecords));
        // The .dbc alone: Wow.exe's load, then the replaced load with the retail rows off. (The retail files are not
        // hidden here: a table the catalogue could not read is refused for the process, so Hidden runs last.)
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(s.load)(&wow->db, nullptr, "test", 1);
        tables::ResetSpellVisuals();
        tables::SetRetailSpellVisuals(false);
        using LoadFn = void(__fastcall*)(WowClientDB_Base*, void*, const char*, int32_t);
        const LoadFn natives[] = {&wxl_db2::native::WowClientDB_Common_SpellVisualRec_Load,
                                  &wxl_db2::native::WowClientDB_Common_SpellVisualKitRec_Load,
                                  &wxl_db2::native::WowClientDB_Common_SpellVisualEffectNameRec_Load,
                                  &wxl_db2::native::WowClientDB_Common_SpellVisualKitModelAttachRec_Load};
        const LoadFn native = natives[static_cast<size_t>(s.table)];
        native(&alone->db, nullptr, "test", 1);
        tables::SetRetailSpellVisuals(true);
        std::string why;
        Check(Same(*wow, *alone, DbcStrings(dbc), why) && wow->db.m_numRecords > 0,
              (std::string(s.name) + ": the .dbc alone loads as Wow.exe loads it " + why).c_str());
        tables::ResetSpellVisuals();
        native(&joined.db, nullptr, "test", 1);
        const tables::Report& r = tables::SpellVisualTableReport(s.table);
        // Every client row of an id the retail rows lack (and not left out with a retail kit) as Wow.exe loaded it.
        size_t same = 0, other = 0;
        for (int32_t i = 0; i < wow->db.m_numRecords; ++i)
        {
            const R& own = wow->db.m_records[i];
            const R* now = Rec(joined.db, own.m_id);
            if (!now || now >= joined.db.m_records + r.stockRows)
                continue;
            bool equal = true;
            for (size_t at = 0; at < sizeof(R); at += 4)
            {
                uint32_t u, v;
                std::memcpy(&u, reinterpret_cast<const uint8_t*>(&own) + at, 4);
                std::memcpy(&v, reinterpret_cast<const uint8_t*>(now) + at, 4);
                if (IsString<R>(at))
                {
                    const char* a = *reinterpret_cast<const char* const*>(reinterpret_cast<const uint8_t*>(&own) + at);
                    const char* b = *reinterpret_cast<const char* const*>(reinterpret_cast<const uint8_t*>(now) + at);
                    equal = equal && Is(a, b);
                }
                else
                    equal = equal && u == v;
            }
            ++(equal ? same : other);
        }
        Check(r.outcome == tables::Outcome::Loaded && r.addedRows > 0 && other == 0 && same == r.stockRows &&
                  r.stockRows + r.replacedRows + r.droppedRows == uint32_t(wow->db.m_numRecords),
              (std::string(s.name) + ": beside the retail rows the client's rows of other ids stay as Wow.exe loads them").c_str());
        std::printf("     %s: %u retail rows, %u rows of the .dbc replaced, %u left out with a retail kit, %u kept (Wow.exe %d)\n",
                    s.name, r.addedRows, r.replacedRows, r.droppedRows, r.stockRows, wow->db.m_numRecords);
    }

    /// The retail tables absent from the data: the .dbc alone, as Wow.exe loads it. Last, because the catalogue keeps a
    /// table it could not read refused for the process.
    void Hidden(const Spec& s, const std::vector<uint8_t>& dbc)
    {
        std::unique_ptr<T<SpellVisualRec>> wow(new T<SpellVisualRec>(s.loadRecords)), alone(new T<SpellVisualRec>(s.loadRecords));
        const auto keep = files::g_files;
        for (auto it = files::g_files.begin(); it != files::g_files.end();)
            it = it->first.find("spellvisual") != std::string::npos && it->first.ends_with(".db2") ? files::g_files.erase(it)
                                                                                                   : std::next(it);
        reinterpret_cast<void(__fastcall*)(void*, void*, const char*, int32_t)>(s.load)(&wow->db, nullptr, "test", 1);
        tables::ResetSpellVisuals();
        wxl_db2::native::WowClientDB_Common_SpellVisualRec_Load(&alone->db, nullptr, "test", 1);
        std::string why;
        Check(Same(*wow, *alone, DbcStrings(dbc), why) && wow->db.m_numRecords > 0,
              (std::string(s.name) + ": without the retail tables the .dbc loads as Wow.exe loads it " + why).c_str());
        files::g_files = keep;
    }

    void Tables(const char* dbcDir, const char* db2Dir)
    {
        files::g_files.clear();
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(db2Dir, ec))
            files::g_files["dbfilesclient\\" + Lower(e.path().filename().string())] = ReadFile(e.path());
        std::vector<uint8_t> dbcs[4];
        for (int i = 0; i < 4; ++i)
        {
            dbcs[i] = FileIn(dbcDir, std::filesystem::path(kSpecs[i].dbc).filename().string());
            files::g_files[kSpecs[i].dbc] = dbcs[i];
        }
        const uintptr_t attachRecords = kSpecs[3].loadRecords;

        auto visuals = std::make_unique<T<SpellVisualRec>>(kSpecs[0].loadRecords);
        auto kits = std::make_unique<T<SpellVisualKitRec>>(kSpecs[1].loadRecords);
        auto names = std::make_unique<T<SpellVisualEffectNameRec>>(kSpecs[2].loadRecords);
        auto attaches = std::make_unique<T<SpellVisualKitModelAttachRec>>(attachRecords);
        Case(kSpecs[0], dbcs[0], *visuals, kSpecs[0].loadRecords);
        Case(kSpecs[1], dbcs[1], *kits, kSpecs[1].loadRecords);
        Case(kSpecs[2], dbcs[2], *names, kSpecs[2].loadRecords);
        Case(kSpecs[3], dbcs[3], *attaches, attachRecords);

        // The G-99 (155805): precast, cast, state, state done; the parachute (9999, an id the client holds): state 8582.
        const SpellVisualRec* car = Rec(visuals->db, 155805);
        Check(car && car->m_precastKit == 358 && car->m_castKit == 112444 && car->m_stateKit == 226438 &&
                  car->m_stateDoneKit == 112445 && car->m_impactKit == 0 && car->m_hasMissile == 0,
              "SpellVisual: 155805 precast 358, cast 112444, state 226438, state done 112445");
        const SpellVisualRec* chute = Rec(visuals->db, 9999);
        Check(chute && chute->m_stateKit == 8582 && chute->m_castKit == 0 && chute - visuals->db.m_records >=
                  int32_t(tables::SpellVisualTableReport(SpellVisualTable::SpellVisual).stockRows),
              "SpellVisual: 9999 is the retail row (state 8582), in place of the client's");
        const SpellVisualRec* boom = Rec(visuals->db, 29092);
        Check(boom && boom->m_castKit == 248373 && boom->m_impactKit == 248374 && boom->m_targetImpactKit == 248375,
              "SpellVisual: 29092 cast 248373, impact 248374 (caster and target events: once), target impact 248375");

        // Kits: the animation of the first SpellVisualAnim, the first sound, no effect slot (the attaches carry them).
        const SpellVisualKitRec* state = Rec(kits->db, 226438);
        const SpellVisualKitRec* cast = Rec(kits->db, 112444);
        const SpellVisualKitRec* chuteKit = Rec(kits->db, 8582);
        const SpellVisualKitRec* precast = Rec(kits->db, 358);
        // A kit's sound: the first of its SpellVisualKitEffect rows of a sound kit (226438: 275404 of five; 112444:
        // 127923 of three).
        Check(state && state->m_animID == 484 && state->m_startAnimID == -1 && state->m_soundID == 275404 &&
                  state->m_charProc[0] == -1,
              "SpellVisualKit: 226438 loops animation 484 (ReclinedMount), the first of its five sounds (275404)");
        Check(cast && cast->m_animID == 54 && cast->m_soundID == 127923, "SpellVisualKit: 112444 animation 54, sound 127923");
        Check(chuteKit && chuteKit->m_animID == 40 && chuteKit->m_soundID == 13362 && chuteKit->m_headEffect == 0,
              "SpellVisualKit: 8582 is the retail kit: animation 40, sound 13362, the parachute by a model attach (head slot 0)");
        Check(precast && precast->m_animID == 123 && precast->m_soundID == 6425,
              "SpellVisualKit: 358 is the retail kit: animation 123 (the one segment of its AnimKit 4817), sound 6425");

        // Model attaches: each retail kit's own; the client's rows of a retail kit left out. An attach's effect name is
        // the name its row names or a copy of it carrying the attach's scale (same model, a new id past the table's).
        const SpellVisualKitModelAttachRec* poof = Rec(attaches->db, 389093);
        const SpellVisualKitModelAttachRec* chuteModel = Rec(attaches->db, 281165);
        const SpellVisualKitModelAttachRec* blast = Rec(attaches->db, 595948);
        const SpellVisualKitModelAttachRec* stateModel = Rec(attaches->db, 279316);
        Check(poof && poof->m_parentSpellVisualKitID == 112445 &&
                  IsNameOrCopy(names->db, poof->m_spellVisualEffectNameID, 1185) &&
                  poof->m_attachmentID == 34,
              "SpellVisualKitModelAttach: 389093 on kit 112445, effect name 1185, chest (34)");
        Check(chuteModel && chuteModel->m_parentSpellVisualKitID == 8582 && chuteModel->m_attachmentID == 16 &&
                  Near(chuteModel->m_offset[2], 1.0f),
              "SpellVisualKitModelAttach: 281165 on kit 8582, the retail origin (-1) on the unit's attachment 16 its "
              "positioner 228 names (the back), 1 yard up");
        Check(stateModel && stateModel->m_parentSpellVisualKitID == 6738 &&
                  IsNameOrCopy(names->db, stateModel->m_spellVisualEffectNameID, 80) &&
                  stateModel->m_attachmentID == 19,
              "SpellVisualKitModelAttach: 279316 on kit 6738 (a state kit), the retail origin (-1) without a positioner on "
              "Base (19): it follows the unit");
        Check(blast && blast->m_parentSpellVisualKitID == 248373 &&
                  IsNameOrCopy(names->db, blast->m_spellVisualEffectNameID, 49469) &&
                  blast->m_attachmentID == -1,
              "SpellVisualKitModelAttach: 595948 on kit 248373 (a cast kit: one shot), effect name 49469, the origin kept "
              "as the client's -1 (the world)");

        // Effect names: the model's path; an id the client holds keeps its name.
        const SpellVisualEffectNameRec* poofName = Rec(names->db, 1185);
        const SpellVisualEffectNameRec* chuteName = Rec(names->db, 3799);
        const SpellVisualEffectNameRec* blastName = Rec(names->db, 49469);
        Check(poofName && Is(poofName->m_name, "HARDCODED Mount Poof"),
              "SpellVisualEffectName: 1185, the client's name kept (the mount poof the client finds by it)");
        Check(chuteName && Is(chuteName->m_name, "Parachute State"), "SpellVisualEffectName: 3799, the client's name kept");
        Check(blastName != nullptr, "SpellVisualEffectName: 49469 (an id the client lacks) added");
        if (FileIn(db2Dir, "modelfilepath.db2").empty())
            std::printf("     skipped: the effect names' model paths need modelfilepath.db2 in WXL_DB2_VISUAL_DIR\n");
        else
        {
            Check(poofName && Is(poofName->m_fileName, "spells\\mountmorph_impactbase_updated.m2"),
                  "SpellVisualEffectName: 1185 the retail model");
            Check(chuteName && Is(chuteName->m_fileName, "spells\\parachute.m2"), "SpellVisualEffectName: 3799 the retail parachute.m2");
            Check(blastName && Is(blastName->m_fileName, "spells\\11gfx_explosion_verticalimpact.m2") &&
                      Is(blastName->m_name, "11gfx_explosion_verticalimpact"),
                  "SpellVisualEffectName: 49469 (an id the client lacks) its model's path and name");
        }

        // Wow.exe's own model attach lists on the joined tables, laid at the client's globals.
        LayAt(kSpecs[1].global, kits->db);
        LayAt(kSpecs[3].global, attaches->db);
        wxl::stock::Stub(0x0076E5E0, reinterpret_cast<const void*>(&ReAllocInPlace));
        reinterpret_cast<void(__cdecl*)()>(wxl::offsets::SpellVisualsInitializeModelAttachLookup)();
        const auto count = reinterpret_cast<uint32_t(__cdecl*)(uint32_t)>(wxl::offsets::SpellVisualsGetModelAttachRecCount);
        const tables::RetailKits retail = tables::JoinedRetailKits();
        uint32_t listed = 0, rows = 0;
        for (uint32_t i = 0; i < retail.count; ++i)
            if (const uint32_t n = count(static_cast<uint32_t>(retail.ids[i])))
                ++listed, rows += n;
        std::printf("     lookup: %u of %u retail kits listed, %u rows (joined: %u kits with %u rows); kit 112445: %u, 8582: %u\n",
                    listed, retail.count, rows, retail.withAttaches, retail.attaches, count(112445), count(8582));
        Check(listed == retail.withAttaches && rows == retail.attaches && count(112445) == 1 && count(8582) == 1 &&
                  count(248373) == 1 && count(226438) == 0,
              "SpellVisualsInitializeModelAttachLookup: each retail kit lists its own attaches, and only them");
        // The client's globals back to empty: the tables are the test's.
        std::memset(reinterpret_cast<uint8_t*>(kSpecs[1].global) + 4, 0, 0x14);
        std::memset(reinterpret_cast<uint8_t*>(kSpecs[3].global) + 4, 0, 0x14);

        Hidden(kSpecs[0], dbcs[0]);
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    const char* dbcDir = std::getenv("WXL_DB2_VISUAL_DBC");
    const char* db2Dir = std::getenv("WXL_DB2_VISUAL_DIR");
    std::string why;
    if (!exe || !wxl::stock::Map(exe, why))
    {
        std::printf("skipped: %s\n", exe ? why.c_str() : "no Wow.exe");
        return wxl::stock::kSkipped;
    }
    if (!dbcDir || !*dbcDir || !db2Dir || !*db2Dir || FileIn(dbcDir, "spellvisual.dbc").empty() ||
        FileIn(db2Dir, "spellvisual.db2").empty())
    {
        std::printf("skipped: set WXL_DB2_VISUAL_DBC (the client's .dbc files) and WXL_DB2_VISUAL_DIR (an export's "
                    "dbfilesclient folder)\n");
        return wxl::stock::kSkipped;
    }
    files::Install();
    Tables(dbcDir, db2Dir);
    return wxl::stock::Result();
}
