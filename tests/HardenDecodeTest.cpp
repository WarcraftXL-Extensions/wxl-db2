// SPDX-License-Identifier: GPL-3.0-or-later
// A truncated or damaged WDC5 file under the services' decoder: the table is refused with a reason, nothing is sized
// by a count the file does not back with bytes, and no exception leaves the load.

#include "Guard.hpp"
#include "table/Db2Table.hpp"

#include "Check.hpp"
#include "Faults.hpp"
#include "Wdc5Writer.hpp"

#include <cstdint>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using test::Check;

    constexpr uint32_t kLayout = 0x0DDBA11u;

    // The header's and a section header's fields a case rewrites (decode/Wdc5Format.hpp).
    constexpr size_t kRecordCount = 136, kHeaderEnd = 204;
    constexpr size_t kSectionBytes = 40, kSectionRecords = 12, kSectionStrings = 16;

    constexpr Field kFields[] = { { "Pair", 2 }, { "Value" }, { "Name" } };
    constexpr Definition kDefinition{ "sample", "sample.db2", kLayout, kFields };

    /// Two sections: three rows with a text each, then two more and a copy.
    std::vector<uint8_t> Sample()
    {
        using test::wdc5w::Row;
        test::wdc5w::Section a, b;
        a.rows = {Row{7, {1, 2, 70, 0}, {{3, "seven"}}}, Row{3, {3, 4, 30, 0}, {{3, "three"}}}, Row{9, {5, 6, 90, 0}, {{3, ""}}}};
        b.rows = {Row{20, {7, 8, 200, 0}, {{3, "twenty"}}}, Row{21, {9, 10, 210, 0}, {{3, "twenty-one"}}}};
        b.copies = {{40, 3}};
        return test::wdc5w::Write(kLayout, {2, 1, 1}, {16, 32, 32}, {a, b});
    }

    void Set(std::vector<uint8_t>& bytes, size_t at, uint32_t value) { std::memcpy(bytes.data() + at, &value, 4); }

    struct Loaded
    {
        test::Ran ran;
        bool ok = false;
        std::string error;
        size_t rows = 0;
    };

    Loaded Load(const std::vector<uint8_t>& bytes, size_t size)
    {
        Loaded out;
        out.ran = test::Run([&] {
            Table table;
            out.ok = table.LoadBytes(kDefinition, bytes.data(), size, &out.error);
            out.rows = table.Rows().size();
        });
        return out;
    }

    /// A damaged file is refused with a reason; what stopped the load otherwise is printed.
    void Refused(const char* what, const std::vector<uint8_t>& bytes)
    {
        const Loaded l = Load(bytes, bytes.size());
        Check(l.ran.Clean() && !l.ok && !l.error.empty(), what);
        std::printf("     %s\n", l.ran.Clean() ? l.error.c_str() : l.ran.Text().c_str());
    }

    void Valid(const std::vector<uint8_t>& sample)
    {
        Table table;
        std::string error;
        const bool ok = table.LoadBytes(kDefinition, sample.data(), sample.size(), &error);
        const wdc5::Row* three = table.Find(3);
        const wdc5::Row* copy = table.Find(40);
        const wdc5::Row* last = table.Find(21);
        Check(ok && table.Rows().size() == 6 && three && copy && last, "the sample: 5 rows and a copy");
        if (!ok || !three || !copy || !last)
            return;
        Check(table.Value(*three, "Pair", 1) == 4 && table.Value(*copy, "Value") == 30 && table.Value(*last, "Pair", 0) == 9 &&
                  std::string(table.String(*three, "Name")) == "three" && std::string(table.String(*last, "Name")) == "twenty-one" &&
                  std::string(table.String(*copy, "Name")) == "three",
              "the sample: values and texts of both sections, the copy its source's");
    }

    /// Counts in the header and the section headers no byte of the file backs.
    void AbsurdCounts(const std::vector<uint8_t>& sample)
    {
        auto bad = sample;
        Set(bad, kRecordCount, 0xFFFFFFFFu);
        Refused("a header stating 4 294 967 295 records is refused", bad);
        bad = sample;
        Set(bad, kRecordCount, 0x10000000u);
        Refused("a header stating 268 435 456 records is refused", bad);
        bad = sample;
        Set(bad, kHeaderEnd + kSectionStrings, 0xFFFFFFF0u);
        Refused("a section stating a 4 GiB string block is refused", bad);
        bad = sample;
        Set(bad, kHeaderEnd + kSectionRecords, 0xFFFFFFFFu);
        Refused("a section stating 4 294 967 295 records is refused", bad);
        bad = sample;
        Set(bad, kHeaderEnd + kSectionBytes + kSectionRecords, 0x33333334u);   // times the record size: 4 in 32 bits
        Refused("a section whose record bytes overflow 32 bits is refused", bad);
    }

    /// Every shorter file: refused, whatever byte it stops at.
    void Truncated(const std::vector<uint8_t>& sample)
    {
        size_t loaded = 0, stopped = 0, silent = 0;
        std::string first;
        for (size_t size = 0; size < sample.size(); ++size)
        {
            const Loaded l = Load(sample, size);
            loaded += l.ran.Clean() && l.ok;
            silent += l.ran.Clean() && !l.ok && l.error.empty();
            if (!l.ran.Clean() && !stopped++)
                first = "cut at " + std::to_string(size) + ": " + l.ran.Text();
        }
        Check(!stopped && !loaded && !silent, "every shorter file is refused with a reason (each length up to the whole file)");
        std::printf("     %zu lengths: %zu loaded, %zu without a reason, %zu stopped%s%s\n", sample.size(), loaded, silent, stopped,
                    first.empty() ? "" : "; ", first.c_str());
    }

    /// Each 32-bit field of the header, the section headers and the field metadata, set to values no file holds.
    void Damaged(const std::vector<uint8_t>& sample)
    {
        uint32_t firstSection = 0;
        std::memcpy(&firstSection, sample.data() + kHeaderEnd + 8, 4);   // where the metadata ends
        size_t cases = 0, stopped = 0, loaded = 0;
        for (size_t at = kRecordCount; at + 4 <= firstSection; at += 4)
            for (uint32_t value : {0xFFFFFFFFu, 0xFFFFFFF0u, 0x80000000u, 0x7FFFFFFFu, 0x40000001u, 0x10000000u, 0x10001u, 0u})
            {
                auto bad = sample;
                Set(bad, at, value);
                const Loaded l = Load(bad, bad.size());
                ++cases;
                loaded += l.ran.Clean() && l.ok;
                if (!l.ran.Clean() && ++stopped <= 12)
                    std::printf("     offset %zu = 0x%08X: %s\n", at, value, l.ran.Text().c_str());
            }
        Check(!stopped, "no damaged header, section header or field metadata stops the load");
        std::printf("     %zu damaged files: %zu stopped the load, %zu still decoded, the others refused\n", cases, stopped, loaded);
    }

    // The entries the client and the other extensions call (Guard.hpp): what the function throws stays inside.
    int g_calls = 0;
    int __cdecl Throws(int)
    {
        ++g_calls;
        throw std::bad_alloc();
    }
    int __cdecl Adds(int a) { return a + 1; }
    void __fastcall ThrowsInLoad(void*, void*, const char*, int32_t)
    {
        ++g_calls;
        throw std::length_error("vector too long");
    }
    const char* __cdecl ThrowsText(uint32_t) { throw 5; }

    void Entries()
    {
        int answer = -1;
        const char* text = "unset";
        const test::Ran ran = test::Run([&] {
            answer = WXL_DB2_ENTRY(Throws)(7);
            answer += WXL_DB2_ENTRY(Throws)(7);
            WXL_DB2_ENTRY(ThrowsInLoad)(nullptr, nullptr, "file", 1);
            text = WXL_DB2_ENTRY(ThrowsText)(1);
        });
        Check(ran.Clean() && g_calls == 3 && answer == 0 && text == nullptr,
              "a guarded entry: what its function throws stays inside, it answers nothing (0, null)");
        std::printf("     %s\n", ran.Text().c_str());
        Check(WXL_DB2_ENTRY(Adds)(41) == 42, "a guarded entry: its function's own answer otherwise");
        std::string failed;
        int ranLoad = 0;
        const test::Ran once = test::Run([&] {
            wxl_db2::guard::Contained([&] { ++ranLoad, throw std::bad_alloc(); }, [&](const char* what) { failed = what; });
        });
        Check(once.Clean() && ranLoad == 1 && !failed.empty(), "a contained load: what it throws is its failure's text, once");
    }
}

int main()
{
    const std::vector<uint8_t> sample = Sample();
    Entries();
    Valid(sample);
    AbsurdCounts(sample);
    Truncated(sample);
    Damaged(sample);
    return test::Result();
}
