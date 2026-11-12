// SPDX-License-Identifier: GPL-3.0-or-later
// Sparse WDC5 tables (records reached through an offset map, strings inline) built in memory: rows, inline strings,
// integers of 1, 2 and 4 bytes, arrays, the padding to 4 bytes, copies, ids without a record, sections under a key left
// out, inline ids, relationship maps in both orders; then damaged files, each refused with its reason and no exception.

#include "decode/Wdc5Table.hpp"
#include "table/Db2Table.hpp"

#include "Check.hpp"
#include "Wdc5SparseWriter.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;
    namespace sw = test::sparsew;

    constexpr uint32_t kLayout = 0x5AA55u;

    // Name (string), Value (int32), Pair (2 x int16), Small (int8), Tooltip (string).
    const std::vector<sw::Field> kFile = {{4, 1, true}, {4, 1, false}, {2, 2, false}, {1, 1, false}, {4, 1, true}};

    std::vector<wdc5::FieldShape> Shapes(bool strings = true)
    {
        return {{1, strings}, {1, false}, {2, false}, {1, false}, {1, strings}};
    }

    /// A plain section (padding of 0 to 3 bytes, a repeated text, an id without a record), a section under an unknown
    /// key (its records zero) with a copy, a third section with copies of a kept row and of a left-out one.
    std::vector<uint8_t> Sample(const sw::Options& options = {})
    {
        sw::Section a, b, c;
        a.rows = {
            sw::Row{10, {100, 1, 2, 3}, {"Fireball", "Hurls a fiery ball."}},     // 9+4+4+1+20 = 38: 2 bytes of padding
            sw::Row{12, {200, 3, 4, 5}, {"", ""}},                                // 1+9+1 = 11: 1
            sw::Row{11, {300, 65535, 7, 255}, {"Fireball", "x"}},                 // 9+9+2 = 20: 0
            sw::Row{13, {}, {}, 0, true},                                         // no record
            sw::Row{14, {0x7FFFFFFFu, 0, 0, 0}, {"Ab", "Cd"}},                    // 3+9+3 = 15: 1
            sw::Row{15, {1, 1, 1, 1}, {"Abcd", ""}},                              // 5+9+1 = 15: 1
            sw::Row{16, {1, 1, 1, 1}, {"Abcde", ""}},                             // 6+9+1 = 16: 0
            sw::Row{17, {1, 1, 1, 1}, {"Abcdefgh", "i"}},                         // 9+9+2 = 20: 0
            sw::Row{18, {1, 1, 1, 1}, {"Ab", ""}},                                // 3+9+1 = 13: 3
        };
        b.rows = {sw::Row{50, {5, 5, 5, 5}, {"secret", "secret"}}};
        b.key = 0x1234;
        b.zeroed = true;
        b.copies = {{60, 50}};
        c.rows = {sw::Row{20, {7, 8, 9, 10}, {"Frostbolt", "Launches a bolt of frost."}}};
        c.copies = {{30, 10}, {31, 50}};
        return sw::Write(kLayout, kFile, {a, b, c}, options);
    }

    bool Same(const char* a, const char* b) { return a && b && std::strcmp(a, b) == 0; }

    uint32_t U32(const std::vector<uint8_t>& bytes, size_t at)
    {
        uint32_t v = 0;
        std::memcpy(&v, bytes.data() + at, 4);
        return v;
    }

    void Set(std::vector<uint8_t>& bytes, size_t at, uint32_t value) { std::memcpy(bytes.data() + at, &value, 4); }

    // decode/Wdc5Format.hpp: the header is 204 bytes, a section header 40 (offset_records_end at +20), a field 4, a column 24.
    constexpr size_t kHeaderEnd = 204, kSectionBytes = 40, kSectionRecordsEnd = 20, kColumnBytes = 24, kColumnCompression = 8;

    bool Refused(const std::vector<uint8_t>& bytes, const std::vector<wdc5::FieldShape>& shapes, const char* reason,
                 std::string* error = nullptr)
    {
        wdc5::Table t;
        std::string why;
        const bool ok = t.Load(bytes.data(), bytes.size(), shapes, kLayout, &why);
        if (error) *error = why;
        if (!ok) std::printf("     refused: %s\n", why.c_str());
        return !ok && why.find(reason) != std::string::npos && t.Rows().empty();
    }

    void Rows()
    {
        const std::vector<uint8_t> file = Sample();
        wdc5::Table t;
        std::string error;
        Check(t.Load(file.data(), file.size(), Shapes(), kLayout, &error), "a sparse table loads with its strings declared");
        if (!error.empty()) std::printf("     %s\n", error.c_str());
        Check(t.Sparse() && t.SkippedSections() == 1, "it is sparse, its section under a key left out");
        // 8 records of section a, 1 of section c, the copy of 10 (30); not 50 nor its copies (60, 31), not 13.
        Check(t.Rows().size() == 10, "rows: the records with bytes and the copies of kept rows");
        Check(!t.Find(13) && !t.Find(50) && !t.Find(60) && !t.Find(31), "no row for an id without a record or a left-out one");

        const wdc5::Row* fire = t.Find(10);
        Check(fire && Same(t.String(*fire, 0), "Fireball") && Same(t.String(*fire, 4), "Hurls a fiery ball."),
              "inline strings read");
        Check(fire && t.Value(*fire, 1) == 100 && t.Value(*fire, 2, 0) == 1 && t.Value(*fire, 2, 1) == 2 && t.Value(*fire, 3) == 3,
              "integers of 4, 2 and 1 bytes after a string");
        const wdc5::Row* blank = t.Find(12);
        Check(blank && Same(t.String(*blank, 0), "") && Same(t.String(*blank, 4), "") && t.Value(*blank, 1) == 200,
              "empty strings read as \"\"");
        const wdc5::Row* again = t.Find(11);
        Check(again && fire && t.String(*again, 0) == t.String(*fire, 0), "a repeated string is held once");
        Check(again && t.Value(*again, 2, 0) == 65535 && t.Value(*again, 3) == 255 && Same(t.String(*again, 4), "x"),
              "the widest values of narrow fields");
        const wdc5::Row* wide = t.Find(14);
        Check(wide && t.Value(*wide, 1) == 0x7FFFFFFFu && Same(t.String(*wide, 4), "Cd"), "a record padded by 1 byte");
        const wdc5::Row* three = t.Find(18);
        Check(three && Same(t.String(*three, 0), "Ab") && t.Value(*three, 1) == 1, "a record padded by 3 bytes");
        const wdc5::Row* none = t.Find(16);
        Check(none && Same(t.String(*none, 0), "Abcde"), "a record without padding");
        const wdc5::Row* frost = t.Find(20);
        Check(frost && Same(t.String(*frost, 4), "Launches a bolt of frost.") && t.Value(*frost, 3) == 10,
              "a later section's records");
        const wdc5::Row* copy = t.Find(30);
        Check(copy && fire && copy->id == 30 && t.String(*copy, 0) == t.String(*fire, 0) && t.Value(*copy, 1) == 100,
              "a copy shares its source's values and strings");
        Check(fire && t.String(*fire, 1) == nullptr && t.String(*fire, 0, 1) == nullptr,
              "no string for an integer field or an element out of range");

        // Through the declared tables.
        constexpr Field kFields[] = {{"Name", 1, true}, {"Value"}, {"Pair", 2}, {"Small"}, {"Tooltip", 1, true}};
        const Definition definition{"sample", "sample.db2", kLayout, kFields};
        Table named;
        Check(named.LoadBytes(definition, file.data(), file.size(), &error), "a declared sparse table loads");
        const wdc5::Row* row = named.Find(20);
        Check(row && Same(named.String(*row, "Name"), "Frostbolt") && named.Value(*row, "Pair", 1) == 9,
              "a declared sparse table's fields by name");
    }

    void Ids()
    {
        // Inline ids: no id list, the id is field 1 (Value); the offset map still lists them.
        sw::Options inlineIds;
        inlineIds.flags = wdc5::kFlagSparse;
        inlineIds.idList = false;
        inlineIds.idIndex = 1;
        sw::Section s;
        s.rows = {sw::Row{70, {70, 0, 0, 0}, {"seventy", ""}}, sw::Row{71, {71, 0, 0, 0}, {"", "seventy-one"}}};
        const std::vector<uint8_t> file = sw::Write(kLayout, kFile, {s}, inlineIds);
        wdc5::Table t;
        Check(t.Load(file.data(), file.size(), Shapes(), kLayout) && t.Find(71) && Same(t.String(*t.Find(71), 4), "seventy-one"),
              "inline ids");
        std::vector<wdc5::FieldShape> idString = Shapes();
        idString[1].string = true;
        Check(Refused(file, idString, "id field"), "a string id field is refused");

        // Ids from the offset map alone (no id list, ids not inline).
        sw::Options mapIds;
        mapIds.idList = false;
        const std::vector<uint8_t> bare = sw::Write(kLayout, kFile, {s}, mapIds);
        wdc5::Table m;
        Check(m.Load(bare.data(), bare.size(), Shapes(), kLayout) && m.Find(70) && Same(m.String(*m.Find(70), 0), "seventy"),
              "ids from the offset map's id list");
    }

    void Relationships()
    {
        sw::Section s;
        s.rows = {sw::Row{5, {1, 0, 0, 0}, {"a", ""}, 900}, sw::Row{6, {2, 0, 0, 0}, {"b", ""}},
                  sw::Row{7, {3, 0, 0, 0}, {"c", ""}, 901}};
        // Flag 0x02: the offset map's ids before the relationship map, entries keyed by row id.
        sw::Options keyed;
        keyed.flags = wdc5::kFlagSparse | wdc5::kFlagNonInlineId | wdc5::kFlagSecondaryKey;
        const std::vector<uint8_t> a = sw::Write(kLayout, kFile, {s}, keyed);
        wdc5::Table t;
        Check(t.Load(a.data(), a.size(), Shapes(), kLayout) && t.Find(5) && t.Find(5)->parentId == 900 &&
                  t.Find(6)->parentId == 0 && t.Find(7)->parentId == 901,
              "relationship map keyed by row id (flag 0x02)");
        // Without it: the relationship map first, entries keyed by record index.
        const std::vector<uint8_t> b = sw::Write(kLayout, kFile, {s});
        wdc5::Table u;
        Check(u.Load(b.data(), b.size(), Shapes(), kLayout) && u.Find(7) && u.Find(7)->parentId == 901 && u.Find(5)->parentId == 900,
              "relationship map keyed by record index");
    }

    void Refusals()
    {
        const std::vector<uint8_t> file = Sample();
        Check(Refused(file, Shapes(false), "longer than its fields"), "strings left undeclared: refused");

        std::vector<wdc5::FieldShape> narrow = Shapes();
        narrow[2].elements = 1;
        Check(Refused(file, narrow, "declared elements"), "declared elements unlike the file's layout: refused");
        std::vector<wdc5::FieldShape> notWide = Shapes();
        notWide[3].string = true; // an 8-bit field
        Check(Refused(file, notWide, "not 32 bits wide"), "a narrow field declared a string: refused");

        const size_t fieldMeta = kHeaderEnd + 3 * kSectionBytes;
        const size_t columns = fieldMeta + kFile.size() * 4;
        std::vector<uint8_t> packed = file;
        Set(packed, columns + 1 * kColumnBytes + kColumnCompression, 1);
        Check(Refused(packed, Shapes(), "compressed"), "a compressed field: refused");

        const uint32_t recordsEnd = U32(file, kHeaderEnd + kSectionRecordsEnd);
        std::vector<uint8_t> ids = file;
        Set(ids, recordsEnd, 999); // the id list's first id
        Check(Refused(ids, Shapes(), "differ"), "an id list unlike the offset map's ids: refused");

        const size_t map = recordsEnd + 9 * 4 + 0; // after the id list (section a has no copies)
        std::vector<uint8_t> outside = file;
        Set(outside, map, 0);
        Check(Refused(outside, Shapes(), "outside its section"), "a record outside its section: refused");
        std::vector<uint8_t> shortened = file;
        shortened[map + 4] = 3; // 3 bytes: "Fir" without its NUL
        shortened[map + 5] = 0;
        Check(Refused(shortened, Shapes(), "runs past its end"), "a string without its NUL: refused");
        std::vector<uint8_t> cut = file;
        cut[map + 4] = 12; // "Fireball\0" and 3 bytes of the int32
        Check(Refused(cut, Shapes(), "shorter than its fields"), "a record shorter than its fields: refused");

        std::vector<uint8_t> stringBlock = file;
        Set(stringBlock, kHeaderEnd + 16, 1); // section a's string_table_size
        Check(Refused(stringBlock, Shapes(), "string block"), "a sparse section with a string block: refused");

        // Every shorter file: refused, no row, no exception (Load catches none here: none may be thrown).
        bool all = true;
        for (size_t n = 0; n < file.size(); ++n)
        {
            wdc5::Table t;
            std::string why;
            if (t.Load(file.data(), n, Shapes(), kLayout, &why) || why.empty() || !t.Rows().empty())
            {
                std::printf("     truncated to %zu bytes: %s\n", n, why.empty() ? "loaded" : why.c_str());
                all = false;
                break;
            }
        }
        Check(all, "every truncation of a sparse file is refused");
    }

    void DiscoveredShapes()
    {
        // record_size as 12.1.7's sparse tables without strings have it: the fixed layout rounded up to 4 bytes.
        sw::Options aligned;
        aligned.recordSize = 20; // 17 bytes of fixed layout
        const std::vector<uint8_t> one = Sample(aligned);
        std::vector<wdc5::FieldShape> found;
        Check(wdc5::Table::DiscoverShapes(one.data(), one.size(), found) && found.size() == 5 && found[2].elements == 2 &&
                  found[4].elements == 1,
              "shapes found in a sparse file: a last field of one element");
        const std::vector<sw::Field> position = {{4, 1, false}, {4, 3, false}}; // as CollectableSourceQuestSparse
        sw::Options packed;
        packed.recordSize = 16;
        sw::Section s;
        s.rows = {sw::Row{1, {9, 1, 2, 3}, {}}};
        const std::vector<uint8_t> three = sw::Write(kLayout, position, {s}, packed);
        wdc5::Table q;
        Check(wdc5::Table::DiscoverShapes(three.data(), three.size(), found) && found.size() == 2 && found[1].elements == 3 &&
                  q.Load(three.data(), three.size(), found, kLayout) && q.Find(1) && q.Value(*q.Find(1), 1, 2) == 3,
              "shapes found in a sparse file: a last array of three, read");

        sw::Options big;
        big.recordSize = 48; // as Spell.db2 of 12.1.7: no record's end
        const std::vector<uint8_t> file = Sample(big);
        wdc5::Table t;
        Check(t.Load(file.data(), file.size(), Shapes(), kLayout), "a record_size beyond the fields' bytes");
    }
}

int main()
{
    Rows();
    Ids();
    Relationships();
    Refusals();
    DiscoveredShapes();
    return test::Result();
}
