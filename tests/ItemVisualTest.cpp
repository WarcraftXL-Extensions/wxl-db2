// SPDX-License-Identifier: GPL-3.0-or-later
// The weapon enchantment visual rows the retail tables make (schemas/itemvisual):
//  - an M2's emitters read from its header, plain (MD20) or chunked (MD21), and bytes that are no model refused;
//  - on an export's tables (WXL_ITEM_VISUAL_DIR: a dbfilesclient folder with itemvisuals.db2 and
//    spellitemenchantment.db2; skipped without): one ItemVisualEffects row per model, ids from the first given, each
//    visual's slots naming them by attachment, the visuals over the emitter limit and those of no named model left out,
//    the enchantments with their retail visual (2443: 199).

#include "Check.hpp"
#include "schemas/itemvisual/ItemVisuals.hpp"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2::itemvisual;
    using test::Check;

    std::vector<uint8_t> Header(uint32_t version, uint32_t ribbons, uint32_t particles)
    {
        std::vector<uint8_t> b(0x140, 0);
        std::memcpy(b.data(), "MD20", 4);
        std::memcpy(b.data() + 4, &version, 4);
        std::memcpy(b.data() + 0x120, &ribbons, 4);
        std::memcpy(b.data() + 0x128, &particles, 4);
        return b;
    }

    std::vector<uint8_t> Chunked(const std::vector<uint8_t>& md20)
    {
        std::vector<uint8_t> b;
        const char pfid[] = "PFID";
        const uint32_t four = 4, id = 123, size = static_cast<uint32_t>(md20.size());
        b.insert(b.end(), "MD21", "MD21" + 4);
        b.insert(b.end(), reinterpret_cast<const uint8_t*>(&size), reinterpret_cast<const uint8_t*>(&size) + 4);
        b.insert(b.end(), md20.begin(), md20.end());
        b.insert(b.end(), pfid, pfid + 4);
        b.insert(b.end(), reinterpret_cast<const uint8_t*>(&four), reinterpret_cast<const uint8_t*>(&four) + 4);
        b.insert(b.end(), reinterpret_cast<const uint8_t*>(&id), reinterpret_cast<const uint8_t*>(&id) + 4);
        return b;
    }

    std::vector<uint8_t> ReadFile(const std::filesystem::path& p)
    {
        std::ifstream in(p, std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
}

int main()
{
    uint32_t n = 0;
    const std::vector<uint8_t> plain = Header(264, 1, 2);
    Check(CountEmitters(plain.data(), plain.size(), n) && n == 3, "MD20 264: ribbons + particles");
    const std::vector<uint8_t> chunked = Chunked(Header(274, 0, 5));
    Check(CountEmitters(chunked.data(), chunked.size(), n) && n == 5, "MD21 274: the MD20 in its chunk");
    const std::vector<uint8_t> old = Header(256, 1, 1);
    Check(!CountEmitters(old.data(), old.size(), n), "an M2 before 264 (other header) refused");
    const uint8_t junk[16] = {'M', 'D', '2', '1', 0xFF, 0xFF, 0xFF, 0xFF};
    Check(!CountEmitters(junk, sizeof junk, n), "a chunk running past the file refused");

    const char* dir = std::getenv("WXL_ITEM_VISUAL_DIR");
    if (!dir || !*dir)
    {
        std::printf("skip: WXL_ITEM_VISUAL_DIR not set\n");
        return test::Result() ? 1 : 77;
    }
    std::vector<uint8_t> files[RetailTables::Count] = {
        ReadFile(std::filesystem::path(dir) / "itemvisuals.db2"),
        ReadFile(std::filesystem::path(dir) / "spellitemenchantment.db2"),
    };
    RetailTables t;
    std::string error;
    Check(t.LoadBytes(files, &error), ("the export's tables decode " + error).c_str());

    // Names: every model but 166024's; weights: 4 emitters a model, 30 for 166006 (Mongoose's high glow).
    const ModelNameFn name = [](uint32_t fdid, std::string& out) {
        if (fdid == 166024)
            return false;
        out = "spells\\enchantments\\" + std::to_string(fdid) + ".m2";
        return true;
    };
    const ModelInfoFn info = [](const std::string& path) {
        ModelInfo i;
        i.found = true;
        i.emitters = path.find("166006") != std::string::npos ? 30 : 4;
        return i;
    };
    Options options;
    options.maxEmitters = 15;
    options.firstEffectId = 216;
    Built b;
    Build(t, name, info, options, b);
    Check(!b.effects.empty() && b.effects.front().m_id == 216, "the effects' ids start at the first given");
    bool sorted = true, paths = true;
    for (size_t i = 0; i < b.effects.size(); ++i)
    {
        sorted = sorted && b.effects[i].m_id == 216 + int32_t(i);
        paths = paths && b.effects[i].m_model == b.paths[i].c_str();
    }
    Check(sorted && paths, "one effect row a model, ids in order, each path its own");
    bool slots = true, under = true;
    for (size_t i = 0; i < b.visuals.size(); ++i)
    {
        for (int32_t s : b.visuals[i].m_slot)
            slots = slots && (s == 0 || (s >= 216 && s < 216 + int32_t(b.effects.size())));
        under = under && b.visualEmitters[i] <= 15;
    }
    Check(slots, "each slot names an effect made, or none");
    Check(under, "no visual over the limit");
    const auto has = [&](int32_t id) {
        for (const auto& v : b.visuals)
            if (v.m_id == id)
                return true;
        return false;
    };
    Check(!has(161), "161 (only 166024, unnamed) left out");
    Check(b.lost.unnamedModels == 1 && b.lost.emptyVisuals >= 1, "the unnamed model counted");
    Check(b.lost.heavy >= 1, "the visuals of 166006 counted over the limit");
    const size_t rows = t[RetailTables::Visuals].Rows().size();
    Check(rows && b.visuals.size() + b.lost.heavy + b.lost.emptyVisuals + b.lost.modelless == rows,
          ("the export's " + std::to_string(rows) + " visuals, each made or counted").c_str());
    bool found = false;
    for (const Enchantment& e : b.enchantments)
        if (e.id == 2443)
            found = e.itemVisual == 199 && e.name && *e.name;
    Check(found, "enchantment 2443: retail visual 199 and a name");
    std::printf("%zu visuals, %zu effects, %zu enchantments; heavy %u, empty %u, modelless %u\n", b.visuals.size(),
                b.effects.size(), b.enchantments.size(), b.lost.heavy, b.lost.emptyVisuals, b.lost.modelless);
    return test::Result();
}
