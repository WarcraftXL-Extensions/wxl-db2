// SPDX-License-Identifier: GPL-3.0-or-later
// The flat table on made-up files: dense and sorted id indexes, ids at the extremes, duplicate ids, the copy
// table, string blobs, the narrowest column widths, and row handles that stay put. Each case also reads back
// identical to the table as it was stored before (ReferenceTable).

#include "ReferenceTable.hpp"
#include "TestFile.hpp"
#include "Wdc5Writer.hpp"

#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::wdc5w::Row;
    using test::wdc5w::Section;

    // Fields: Small (8 bits), Mid (16 bits), Big (32 bits), Name (string), Pair x2 (16 bits). Elements: 7 in all.
    const std::vector<uint16_t> kShapes = {1, 1, 1, 1, 2};
    const std::vector<uint8_t> kWidths = {8, 16, 32, 32, 16};
    const std::vector<wdc5::FieldShape> kFieldShapes = {{1}, {1}, {1}, {1}, {2}};

    Row MakeRow(uint32_t id, uint32_t small, uint32_t mid, uint32_t big, const char* name = nullptr)
    {
        Row row;
        row.id = id;
        row.values = {small, mid, big, 0, id & 0xFFFF, (id >> 3) & 0xFFFF};
        if (name) row.texts[3] = name;
        return row;
    }

    wdc5::Table LoadTable(const std::vector<Section>& sections, std::vector<uint8_t>& file, test::ReferenceTable* reference = nullptr)
    {
        file = test::wdc5w::Write(0x77, kShapes, kWidths, sections);
        wdc5::Table table;
        std::string error;
        const bool loaded = table.Load(file.data(), file.size(), kFieldShapes, 0, &error);
        WXL_CHECK(loaded);
        if (!loaded) std::printf("load: %s\n", error.c_str());
        if (reference) WXL_CHECK(reference->Load(file.data(), file.size(), kFieldShapes));
        return table;
    }

    /// Every row, every column and every string reads back as the reference table has it.
    void CheckParity(const wdc5::Table& table, const test::ReferenceTable& reference)
    {
        WXL_CHECK(table.Rows().size() == reference.rows.size());
        bool same = table.Rows().size() == reference.rows.size();
        for (size_t i = 0; same && i < reference.rows.size(); ++i)
        {
            const wdc5::Row& row = table.Rows()[i];
            const test::ReferenceRow& old = reference.rows[i];
            same &= row.id == old.id;
            for (size_t f = 0; f < kShapes.size(); ++f)
            {
                for (size_t e = 0; e < kShapes[f]; ++e)
                    same &= table.Value(row, f, e) == old.values[reference.fieldOffsets[f] + e];
                const char* a = table.String(row, f, 0);
                const char* b = reference.String(old, f, 0);
                same &= (a == nullptr) == (b == nullptr) && (!a || std::string(a) == b);
            }
            same &= table.Find(row.id) != nullptr && table.Find(row.id)->id == row.id;
        }
        WXL_CHECK(same);
        bool finds = true;
        for (const auto& [id, at] : reference.byId)
        {
            const wdc5::Row* row = table.Find(id);
            finds &= row && row->id == id && table.Value(*row, 2) == reference.rows[at].values[reference.fieldOffsets[2]];
        }
        WXL_CHECK(finds);
    }

    void TestDenseIndex()
    {
        Section section;
        for (uint32_t id = 1; id <= 40; ++id) section.rows.push_back(MakeRow(id, id, id * 300, 0x01000000u + id));
        section.rows.erase(section.rows.begin() + 9); // a hole: 10 is absent
        std::vector<uint8_t> file;
        test::ReferenceTable reference;
        const wdc5::Table table = LoadTable({section}, file, &reference);
        const wdc5::Footprint f = table.Measure();
        WXL_CHECK(f.denseIndex);
        WXL_CHECK(table.Find(10) == nullptr && table.Find(0) == nullptr && table.Find(41) == nullptr);
        WXL_CHECK(table.Find(1) && table.Find(40) && table.Value(*table.Find(40), 0) == 40);
        WXL_CHECK(table.Value(*table.Find(7), 1) == 2100 && table.Value(*table.Find(7), 2) == 0x01000007u);
        CheckParity(table, reference);
    }

    void TestSortedIndexAtTheExtremes()
    {
        // 0, 1, 2^31, 2^32-1 and a few more: far too spread for a dense array, listed ascending.
        Section section;
        for (uint32_t id : {0u, 1u, 7u, 5000u, 0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0xFFFFFFFEu, 0xFFFFFFFFu})
            section.rows.push_back(MakeRow(id, id & 0xFF, id & 0xFFFF, id));
        std::vector<uint8_t> file;
        test::ReferenceTable reference;
        wdc5::Table table = LoadTable({section}, file, &reference);
        wdc5::Footprint f = table.Measure();
        WXL_CHECK(!f.denseIndex);
        WXL_CHECK(f.indexBytes == section.rows.size() * 4); // ids only: the rows already ascend
        for (const Row& row : section.rows)
        {
            const wdc5::Row* found = table.Find(row.id);
            WXL_CHECK(found && found->id == row.id && table.Value(*found, 2) == row.id);
        }
        WXL_CHECK(table.Find(2) == nullptr && table.Find(0x7FFFFFFEu) == nullptr && table.Find(0x80000002u) == nullptr);
        CheckParity(table, reference);

        // The same ids in file order scrambled: a permutation rides along.
        Section scrambled;
        for (size_t i : {4u, 0u, 8u, 2u, 6u, 1u, 7u, 3u, 5u}) scrambled.rows.push_back(section.rows[i]);
        test::ReferenceTable scrambledReference;
        table = LoadTable({scrambled}, file, &scrambledReference);
        f = table.Measure();
        WXL_CHECK(!f.denseIndex && f.indexBytes == scrambled.rows.size() * 8);
        for (const Row& row : scrambled.rows)
        {
            const wdc5::Row* found = table.Find(row.id);
            WXL_CHECK(found && found->id == row.id && table.Value(*found, 2) == row.id);
        }
        WXL_CHECK(table.Find(0xFFFFFFFDu) == nullptr);
        CheckParity(table, scrambledReference);
    }

    void TestOneRowAndEmpty()
    {
        std::vector<uint8_t> file;
        Section one;
        one.rows.push_back(MakeRow(0x80000000u, 1, 2, 3));
        wdc5::Table table = LoadTable({one}, file);
        WXL_CHECK(table.Find(0x80000000u) && !table.Find(0) && !table.Find(0x7FFFFFFFu) && !table.Find(0x80000001u));
        Section none;
        table = LoadTable({none}, file);
        WXL_CHECK(table.Rows().empty() && !table.Find(0) && !table.Find(1));
    }

    void TestDuplicateIdsLastWins()
    {
        Section section;
        section.rows = {MakeRow(5, 1, 1, 100), MakeRow(900000, 2, 2, 200), MakeRow(5, 3, 3, 300)};
        std::vector<uint8_t> file;
        test::ReferenceTable reference;
        const wdc5::Table table = LoadTable({section}, file, &reference);
        WXL_CHECK(table.Find(5) && table.Value(*table.Find(5), 2) == 300);
        CheckParity(table, reference);
    }

    void TestCopyTable()
    {
        Section plain;
        for (uint32_t id = 1; id <= 6; ++id) plain.rows.push_back(MakeRow(id, id, id, 0xA0000000u + id, id == 2 ? "two" : nullptr));
        std::vector<uint8_t> file;
        const wdc5::Footprint without = LoadTable({plain}, file).Measure();

        Section copied = plain;
        copied.copies = {{40, 2}, {41, 40}, {1000000, 3}}; // 41 copies a copy
        test::ReferenceTable reference;
        const wdc5::Table table = LoadTable({copied}, file, &reference);
        const wdc5::Footprint f = table.Measure();
        WXL_CHECK(table.Rows().size() == 9 && f.records == 6);
        WXL_CHECK(f.valueBytes == without.valueBytes && f.stringBytes == without.stringBytes); // nothing duplicated
        const wdc5::Row* source = table.Find(2);
        for (uint32_t id : {40u, 41u})
        {
            const wdc5::Row* copy = table.Find(id);
            WXL_CHECK(copy && copy != source && copy->record == source->record);
            WXL_CHECK(table.Value(*copy, 2) == 0xA0000002u && std::string(table.String(*copy, 3, 0)) == "two");
        }
        WXL_CHECK(table.Find(1000000) && table.Value(*table.Find(1000000), 2) == 0xA0000003u);
        CheckParity(table, reference);
    }

    void TestStrings()
    {
        Section a, b; // two sections: their string blocks join in order
        a.rows = {MakeRow(1, 0, 0, 0, "alpha"), MakeRow(2, 0, 0, 0), MakeRow(3, 0, 0, 0, "gamma ray")};
        b.rows = {MakeRow(4, 0, 0, 0, "delta"), MakeRow(5, 0, 0, 0, "")};
        std::vector<uint8_t> file;
        test::ReferenceTable reference;
        const wdc5::Table table = LoadTable({a, b}, file, &reference);
        WXL_CHECK(std::string(table.String(*table.Find(1), 3)) == "alpha");
        WXL_CHECK(std::string(table.String(*table.Find(2), 3)).empty());
        WXL_CHECK(std::string(table.String(*table.Find(3), 3)) == "gamma ray");
        WXL_CHECK(std::string(table.String(*table.Find(4), 3)) == "delta");
        WXL_CHECK(std::string(table.String(*table.Find(5), 3)).empty());
        WXL_CHECK(table.String(*table.Find(1), 0) == nullptr && table.String(*table.Find(1), 3, 1) == nullptr);
        // One blob: every text lies inside the same block.
        const char* x = table.String(*table.Find(1), 3);
        const char* y = table.String(*table.Find(4), 3);
        WXL_CHECK(y > x && static_cast<size_t>(y - x) < table.Measure().stringBytes);
        CheckParity(table, reference);
    }

    void TestNarrowWidths()
    {
        Section section;
        section.rows = {MakeRow(1, 255, 65535, 0xFFFFFFFFu), MakeRow(2, 0, 256, 65536), MakeRow(3, 1, 0, 0x80000000u)};
        std::vector<uint8_t> file;
        test::ReferenceTable reference;
        const wdc5::Table table = LoadTable({section}, file, &reference);
        const wdc5::Footprint f = table.Measure();
        // Small: 1 byte, Mid: 2, Big: 4, Name: always 0 so 0 bytes, Pair: Pair[0] holds ids up to 3 (1 byte), Pair[1] is 0.
        WXL_CHECK(f.stride == 1 + 2 + 4 + 0 + 1 + 0); // Pair[1] is always 0 here
        WXL_CHECK(table.Value(*table.Find(1), 0) == 255 && table.Value(*table.Find(1), 1) == 65535);
        WXL_CHECK(table.Value(*table.Find(1), 2) == 0xFFFFFFFFu && table.Value(*table.Find(2), 1) == 256);
        WXL_CHECK(table.Value(*table.Find(2), 2) == 65536 && table.Value(*table.Find(3), 2) == 0x80000000u);
        WXL_CHECK(table.Value(*table.Find(3), 3) == 0 && table.Value(*table.Find(3), 4, 1) == 0 && table.Value(*table.Find(3), 4, 2) == 0);
        WXL_CHECK(table.Value(*table.Find(3), 9) == 0);
        CheckParity(table, reference);
    }

    void TestRowHandlesStayPut()
    {
        Section section;
        for (uint32_t id = 1; id <= 50; ++id) section.rows.push_back(MakeRow(id * 1000, id, id, id));
        std::vector<uint8_t> file;
        wdc5::Table table = LoadTable({section}, file);
        const wdc5::Row* before = table.Find(25000);
        WXL_CHECK(before == &table.Rows()[24]);
        wdc5::Table moved = std::move(table); // the buffers move, the handles stay valid
        WXL_CHECK(moved.Find(25000) == before && moved.Value(*before, 0) == 25);
    }
}

int main()
{
    TestDenseIndex();
    TestSortedIndexAtTheExtremes();
    TestOneRowAndEmpty();
    TestDuplicateIdsLastWins();
    TestCopyTable();
    TestStrings();
    TestNarrowWidths();
    TestRowHandlesStayPut();
    std::printf(g_failures ? "FAILED: %d\n" : "flat storage: ok\n", g_failures);
    return g_failures ? 1 : 0;
}
