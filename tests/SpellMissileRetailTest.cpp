// SPDX-License-Identifier: GPL-3.0-or-later
// The projectiles of the retail spell visuals (SpellVisualMissile) as Build makes them into the client's SpellVisual
// rows, on real files:
//  - the retail visual of Fireball (182402) and of Frostbolt (64829) get a projectile: their missile set's model (an
//    effect name, its row made with the model's path), sound, follow-ground, attachments as the client's index;
//  - on the visuals both clients hold with a projectile (the client's SpellVisual.dbc), the rows Build makes from the
//    retail tables hold the client's own values, field by field (the counts printed are those of
//    wxl_docs/extensions/wxl-db2/retail-conversions.md);
//  - a motion the client's SpellMissileMotion lacks is not carried; without the missile table or with the projectiles
//    off, no visual has one (the build before them).
//
// WXL_DB2_MISSILE_RETAIL: a folder with the eight retail spell visual tables, flat (the 12.1.7 reference
// DBFilesClient folder); WXL_DB2_MISSILE_DBC: the client's DBFilesClient folder (SpellVisual.dbc,
// SpellMissileMotion.dbc); WXL_DB2_MISSILE_LISTFILE (optional): a listfile.csv for the models' paths (else the
// fallback fdid\<id>.m2). Skipped (77) without the two folders.

#include "schemas/spellvisual/SpellVisuals.hpp"
#include "tables/TableTexts.hpp"

#include "Check.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using namespace wxl_db2::client;
    using spellvisual::RetailTables;
    using test::Check;
    namespace fs = std::filesystem;

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::vector<uint8_t> FileIn(const char* dir, const std::string& name)
    {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(dir, ec))
            if (Lower(e.path().filename().string()) == name)
            {
                std::ifstream in(e.path(), std::ios::binary);
                return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            }
        return {};
    }

    /// A WDBC file's records (header: 'WDBC', records, fields, record size, string size).
    struct Dbc
    {
        uint32_t records = 0, size = 0;
        std::vector<uint8_t> bytes;
        const uint8_t* Row(uint32_t i) const { return bytes.data() + 20 + size_t(i) * size; }
    };

    bool ReadDbc(const char* dir, const char* name, Dbc& out)
    {
        out.bytes = FileIn(dir, name);
        if (out.bytes.size() < 20 || std::memcmp(out.bytes.data(), "WDBC", 4) != 0)
            return false;
        std::memcpy(&out.records, out.bytes.data() + 4, 4);
        std::memcpy(&out.size, out.bytes.data() + 12, 4);
        return out.bytes.size() >= 20 + size_t(out.records) * out.size;
    }

    std::unordered_set<uint32_t> g_motions;
    bool MotionKnown(uint32_t id) { return g_motions.count(id) != 0; }

    std::unordered_map<uint32_t, std::string> g_paths;
    bool ModelName(uint32_t id, char* out, uint32_t size)
    {
        const auto it = g_paths.find(id);
        if (it == g_paths.end())
        {
            std::snprintf(out, size, "fdid\\%u.m2", id);
            return false;
        }
        std::snprintf(out, size, "%s", it->second.c_str());
        return true;
    }

    /// The listfile's model paths ('\' separators), for the ids it names.
    void ReadListfile(const char* path)
    {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line))
        {
            const size_t semi = line.find(';');
            if (semi == std::string::npos || line.size() < semi + 4 || line.compare(line.size() - 3, 3, ".m2") != 0)
                continue;
            std::string p = line.substr(semi + 1);
            for (char& c : p)
                if (c == '/')
                    c = '\\';
            g_paths[static_cast<uint32_t>(std::strtoul(line.c_str(), nullptr, 10))] = p;
        }
    }

    const SpellVisualRec* Find(const spellvisual::Built& b, int32_t id)
    {
        for (const SpellVisualRec& v : b.visuals)
            if (v.m_id == id)
                return &v;
        return nullptr;
    }

    const SpellVisualEffectNameRec* FindName(const spellvisual::Built& b, int32_t id)
    {
        for (const SpellVisualEffectNameRec& n : b.names)
            if (n.m_id == id)
                return &n;
        return nullptr;
    }

    bool Is(const void* a, const char* b) { return a && b && std::string(tables::TextOf(a)) == b; }

    struct Count
    {
        uint32_t same = 0, all = 0;
        void Add(bool equal) { ++all, same += equal; }
        double Share() const { return all ? double(same) / all : 0.0; }
    };

    void Run(const char* retailDir, const char* dbcDir, bool named)
    {
        std::vector<uint8_t> files[RetailTables::Count];
        for (int i = 0; i < RetailTables::Count; ++i)
            files[i] = FileIn(retailDir, RetailTables::FileName(static_cast<RetailTables::Index>(i)));
        RetailTables t;
        std::string error;
        Check(t.LoadBytes(files, &error) && t.HasMissiles(), ("the eight retail tables decode " + error).c_str());

        spellvisual::Options options;
        options.motionKnown = &MotionKnown;
        spellvisual::Built b;
        spellvisual::Build(t, &ModelName, b, options);
        const spellvisual::Lost& l = b.lost;
        std::printf("     %zu visuals, %u with a projectile; not carried: %u sets without rows, %u after a set's first, %u "
                    "positioners, %u motions the client lacks, %u drawing nothing, %u flags; %u raw attachments; %u "
                    "visuals with flags the client does not read\n",
                    b.visuals.size(), b.missiles, l.missiles, l.extraMissiles, l.missilePositioners, l.missileMotions,
                    l.modellessMissiles, l.missileFlags, l.rawAttachments, l.flags);

        // Fireball's retail visual: missile set 24112, its row 28875 (effect name 26259, model 1327009, sound 349558,
        // attachment -1, destination 34 the chest, follow ground 100 / 300 / 750, flags 0x204, motion 3932).
        const SpellVisualRec* fire = Find(b, 182402);
        Check(fire && fire->m_hasMissile == 1 && fire->m_missileModel == 26259 && fire->m_missileSound == 349558,
              "182402 (Fireball): a projectile, model 26259, sound 349558");
        Check(fire && fire->m_missileAttachment == -1 && fire->m_missileDestinationAttachment == 1 &&
                  (fire->m_flags & spellvisual::kRawAttachments) == 0,
              "182402: from the unit's fire position (-1), to the chest (34: the client's index 1)");
        Check(fire && fire->m_missileFollowGroundHeight == 100 && fire->m_missileFollowGroundDropSpeed == 300 &&
                  fire->m_missileFollowGroundApproach == 750 && fire->m_missileFollowGroundFlags == 4 && fire->m_flags == 1,
              "182402: follow ground 100 / 300 / 750, its flags 0x4 (0x200 retail's), the visual's flag 0x1");
        Check(fire && fire->m_missileMotion == (MotionKnown(3932) ? 3932 : 0),
              "182402: motion 3932 only if the client's SpellMissileMotion holds it");
        const SpellVisualEffectNameRec* fireModel = FindName(b, 26259);
        Check(fireModel && Is(fireModel->m_fileName, named ? "spells\\cfx_mage_fireball_missile.m2" : "fdid\\1327009.m2") &&
                  fireModel->m_scale == 1.0f,
              "182402: effect name 26259 made, the model's path (cfx_mage_fireball_missile.m2), scale 1");
        const SpellVisualRec* frost = Find(b, 64829);
        const SpellVisualEffectNameRec* frostModel = FindName(b, 29810);
        Check(frost && frost->m_hasMissile == 1 && frost->m_missileModel == 29810 && frostModel &&
                  Is(frostModel->m_fileName, named ? "spells\\cfx_mage_frostbolt_missile.m2" : "fdid\\1598570.m2"),
              "64829 (Frostbolt): a projectile, model 29810 (cfx_mage_frostbolt_missile.m2)");
        const SpellVisualRec* talents = Find(b, 20006);
        Check(talents && talents->m_hasMissile == 0 && talents->m_missileModel == 0,
              "20006 (Changing Talents): no missile set, no projectile");

        // The visuals both clients hold with a projectile: the client's own values, field by field.
        Dbc dbc;
        Check(ReadDbc(dbcDir, "spellvisual.dbc", dbc) && dbc.size == sizeof(SpellVisualRec), "the client's SpellVisual.dbc");
        std::unordered_map<int32_t, const SpellVisualRec*> made;
        for (const SpellVisualRec& v : b.visuals)
            made[v.m_id] = &v;
        Count has, model, sound, from, to, ground, motion, flags, offsets;
        uint32_t remodelled = 0, weapons = 0;
        for (uint32_t i = 0; i < dbc.records; ++i)
        {
            SpellVisualRec own;
            std::memcpy(&own, dbc.Row(i), sizeof own);
            const auto it = made.find(own.m_id);
            if (it == made.end())
                continue;
            const SpellVisualRec& v = *it->second;
            flags.Add((own.m_flags & spellvisual::kClientVisualFlags) == (v.m_flags & spellvisual::kClientVisualFlags));
            if (!own.m_hasMissile || !v.m_hasMissile)
            {
                if (own.m_hasMissile)
                    has.Add(false);
                continue;
            }
            has.Add(true);
            // A model of another id is retail's own (a projectile remade): not a translation to check.
            if (own.m_missileModel == v.m_missileModel)
                model.Add(true), weapons += own.m_missileModel < 0;
            else
                ++remodelled;
            sound.Add(own.m_missileSound == v.m_missileSound);
            const bool raw = (v.m_flags & spellvisual::kRawAttachments) != 0;
            from.Add(!raw && own.m_missileAttachment == v.m_missileAttachment);
            to.Add(!raw && own.m_missileDestinationAttachment == v.m_missileDestinationAttachment);
            // The follow-ground values the client reads: all of them when its flag 0x1 is set, none else.
            if (own.m_missileFollowGroundFlags & 1)
                ground.Add(own.m_missileFollowGroundHeight == v.m_missileFollowGroundHeight &&
                           own.m_missileFollowGroundDropSpeed == v.m_missileFollowGroundDropSpeed &&
                           own.m_missileFollowGroundApproach == v.m_missileFollowGroundApproach &&
                           (own.m_missileFollowGroundFlags & 0xD) == (v.m_missileFollowGroundFlags & 0xD));
            else
                ground.Add((v.m_missileFollowGroundFlags & 1) == 0);
            if (!own.m_missileMotion || MotionKnown(static_cast<uint32_t>(own.m_missileMotion)))
                motion.Add(own.m_missileMotion == v.m_missileMotion);
            offsets.Add(std::memcmp(own.m_missileCastOffset, v.m_missileCastOffset, 24) == 0);
        }
        std::printf("     both clients, a projectile in the client's row: %u of %u made with one; the same model %u (%u "
                    "weapons), another model %u; sound %u/%u, attachment %u/%u, destination %u/%u, follow ground %u/%u, "
                    "motion %u/%u, offsets %u/%u; visual flags the client reads %u/%u (every visual both hold)\n",
                    has.same, has.all, model.same, weapons, remodelled, sound.same, sound.all, from.same, from.all, to.same,
                    to.all, ground.same, ground.all, motion.same, motion.all, offsets.same, offsets.all, flags.same,
                    flags.all);
        Check(has.all > 1700 && has.Share() > 0.99, "both clients: the client's projectiles are made (99 %)");
        Check(model.same + remodelled == has.same && model.same > 1600 && weapons > 60,
              "both clients: the same model id where retail kept it, weapons (-1..-5) included");
        Check(sound.Share() > 0.96, "both clients: the projectile's sound (96 %)");
        Check(from.Share() > 0.99 && to.Share() > 0.99, "both clients: the attachments as the client's index (99 %)");
        Check(ground.Share() > 0.99, "both clients: the follow-ground the client reads (99 %)");
        Check(motion.Share() > 0.97, "both clients: the motion, where the client holds it (97 %)");
        Check(offsets.Share() > 0.99, "both clients: the cast and impact offsets (99 %)");
        Check(flags.Share() > 0.98, "both clients: the visual flags the client reads (98 %)");

        // A motion the client lacks is never carried.
        bool unknown = false;
        for (const SpellVisualRec& v : b.visuals)
            unknown = unknown || (v.m_missileMotion && !MotionKnown(static_cast<uint32_t>(v.m_missileMotion)));
        Check(!unknown && l.missileMotions > 0, "no motion the client's SpellMissileMotion lacks");
        // Every index the client reads unchecked stays in its table.
        bool inTable = true;
        for (const SpellVisualRec& v : b.visuals)
            if (!(v.m_flags & spellvisual::kRawAttachments))
                inTable = inTable && v.m_missileDestinationAttachment >= 0 && v.m_missileDestinationAttachment < 16 &&
                          v.m_missileAttachment >= -1 && v.m_missileAttachment < 16;
        Check(inTable, "every destination index in the client's table of 16 (raw ids under flag 0x200 else)");

        // Off, or without the missile table: the build before the projectiles.
        spellvisual::Options off;
        off.missiles = false;
        spellvisual::Built before;
        spellvisual::Build(t, &ModelName, before, off);
        const SpellVisualRec* fireOff = Find(before, 182402);
        Check(fireOff && fireOff->m_hasMissile == 0 && fireOff->m_missileModel == 0 && fireOff->m_flags == 0 &&
                  fireOff->m_missileDestinationAttachment == 1 && before.missiles == 0 && !FindName(before, 26259),
              "RetailSpellMissiles off: no projectile, no flag, no name row for the missile model");
        files[RetailTables::Missile].clear();
        RetailTables none;
        spellvisual::Built without;
        Check(none.LoadBytes(files, &error) && !none.HasMissiles(), "without SpellVisualMissile the seven tables still load");
        spellvisual::Build(none, &ModelName, without, options);
        const SpellVisualRec* fireNone = Find(without, 182402);
        Check(fireNone && fireNone->m_hasMissile == 0 && without.missiles == 0 && without.lost.missiles > 20000,
              "without SpellVisualMissile: no projectile, each missile set counted");
    }
}

int main()
{
    const char* retailDir = std::getenv("WXL_DB2_MISSILE_RETAIL");
    const char* dbcDir = std::getenv("WXL_DB2_MISSILE_DBC");
    const char* listfile = std::getenv("WXL_DB2_MISSILE_LISTFILE");
    if (!retailDir || !*retailDir || !dbcDir || !*dbcDir || FileIn(retailDir, "spellvisualmissile.db2").empty() ||
        FileIn(dbcDir, "spellvisual.dbc").empty())
    {
        std::printf("skipped: set WXL_DB2_MISSILE_RETAIL (the eight retail spell visual tables) and WXL_DB2_MISSILE_DBC "
                    "(the client's .dbc files)\n");
        return 77;
    }
    Dbc motions;
    if (ReadDbc(dbcDir, "spellmissilemotion.dbc", motions))
        for (uint32_t i = 0; i < motions.records; ++i)
        {
            uint32_t id;
            std::memcpy(&id, motions.Row(i), 4);
            g_motions.insert(id);
        }
    std::printf("     the client's SpellMissileMotion: %zu motions\n", g_motions.size());
    const bool named = listfile && *listfile;
    if (named)
        ReadListfile(listfile);
    Run(retailDir, dbcDir, named);
    return test::Result();
}
