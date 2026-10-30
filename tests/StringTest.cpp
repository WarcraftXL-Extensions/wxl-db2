// SPDX-License-Identifier: GPL-3.0-or-later
// Reads the string fields of small WDC5 tables built in memory.

#include "decode/Wdc5Format.hpp"
#include "table/Db2Table.hpp"

#include "TestFile.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;

    // WDC5 sample over two sections: ID, Name (string), Tags (2 strings), Value (8 bits).
    constexpr uint32_t kRecordBytes = 17; // 4 + 4 + 2 * 4 + 1
    constexpr uint32_t kNameAt = 4;
    constexpr uint32_t kTagsAt = 8;
    constexpr uint32_t kRecordCount = 3; // two in the first section, one in the second
    constexpr uint32_t kBadDistance = 0xFFFFFF00u;

    const char kStrings0[] = "\0first\0second\0a"; // "first" at 1, "second" at 7, "a" at 14
    const char kStrings1[] = "third\0b";           // "third" at 0, "b" at 6

    /// Where a string of a section's block sits in the joined blob: every record, then every block.
    uint32_t BlobAt(uint32_t section, uint32_t offset)
    {
        return kRecordCount * kRecordBytes + (section ? static_cast<uint32_t>(sizeof(kStrings0)) : 0u) + offset;
    }

    /// One record; each string is given by its blob position, 0 for none, and stored as the distance
    /// from its field's own blob position.
    void PutRecord(Bytes& out, uint32_t record, uint32_t id, uint32_t name, uint32_t tag0, uint32_t tag1)
    {
        const uint32_t base = record * kRecordBytes;
        const auto distance = [](uint32_t target, uint32_t field) { return target ? target - field : 0u; };
        out.Put(id);
        out.Put(distance(name, base + kNameAt));
        out.Put(distance(tag0, base + kTagsAt));
        out.Put(tag1 == kBadDistance ? kBadDistance : distance(tag1, base + kTagsAt + sizeof(uint32_t)));
        out.Put(uint8_t{ 42 });
    }

    std::vector<uint8_t> BuildWdc5Strings()
    {
        using C = wdc5::Compression;
        Bytes b;
        wdc5::Header header{};
        header.magic = wdc5::kMagic;
        header.recordCount = kRecordCount;
        header.fieldCount = 4;
        header.recordSize = kRecordBytes;
        header.stringTableSize = sizeof(kStrings0) + sizeof(kStrings1);
        header.sectionCount = 2;
        b.Put(header);

        wdc5::SectionHeader first{};
        first.recordCount = 2;
        first.stringTableSize = sizeof(kStrings0);
        wdc5::SectionHeader second{};
        second.recordCount = 1;
        second.stringTableSize = sizeof(kStrings1);
        second.copyTableCount = 1;
        const size_t firstAt = b.Put(first);
        const size_t secondAt = b.Put(second);

        b.Put(wdc5::FieldMeta{ 0, 0 });
        b.Put(wdc5::FieldMeta{ 0, kNameAt });
        b.Put(wdc5::FieldMeta{ 0, kTagsAt });
        b.Put(wdc5::FieldMeta{ 24, 16 });
        b.Put(wdc5::ColumnMeta{ 0, 32, 0, static_cast<uint32_t>(C::None), 0, 0, 0 });
        b.Put(wdc5::ColumnMeta{ 32, 32, 0, static_cast<uint32_t>(C::None), 0, 0, 0 });
        b.Put(wdc5::ColumnMeta{ 64, 64, 0, static_cast<uint32_t>(C::None), 0, 0, 0 });
        b.Put(wdc5::ColumnMeta{ 128, 8, 0, static_cast<uint32_t>(C::Immediate), 0, 8, 0 });

        first.fileOffset = b.Size();
        b.PutAt(firstAt, first);
        PutRecord(b, 0, 1, BlobAt(0, 1), BlobAt(0, 14), 0);
        PutRecord(b, 1, 2, BlobAt(0, 7), BlobAt(1, 6), kBadDistance);
        b.PutBytes(kStrings0, sizeof(kStrings0));

        second.fileOffset = b.Size();
        b.PutAt(secondAt, second);
        PutRecord(b, 2, 3, BlobAt(1, 0), BlobAt(0, 1), 0);
        b.PutBytes(kStrings1, sizeof(kStrings1));
        b.Put(uint32_t{ 40 }); // copy table: 40 copies 3
        b.Put(uint32_t{ 3 });
        return b.data;
    }

    constexpr Field kFields[] = { { "ID" }, { "Name" }, { "Tags", 2 }, { "Value" } };
    constexpr Definition kDefinition{ "strings", "strings.db2", 0, kFields };

    bool Is(const char* text, const char* expected) { return text && std::string(text) == expected; }

    void TestWdc5Strings()
    {
        const std::vector<uint8_t> bytes = BuildWdc5Strings();
        Table table;
        std::string error;
        WXL_CHECK(table.LoadBytes(kDefinition, bytes.data(), bytes.size(), &error));
        if (!error.empty()) std::printf("wdc5 strings: %s\n", error.c_str());

        const wdc5::Row* one = table.Find(1);
        const wdc5::Row* two = table.Find(2);
        const wdc5::Row* three = table.Find(3);
        const wdc5::Row* copy = table.Find(40);
        WXL_CHECK(one && two && three && copy);
        if (!one || !two || !three || !copy) return;

        WXL_CHECK(Is(table.String(*one, "Name"), "first"));
        WXL_CHECK(Is(table.String(*one, "Tags", 0), "a"));
        WXL_CHECK(Is(table.String(*one, "Tags", 1), ""));
        WXL_CHECK(Is(table.String(*two, "Name"), "second"));
        WXL_CHECK(Is(table.String(*two, "Tags", 0), "b"));
        WXL_CHECK(Is(table.String(*three, "Name"), "third"));
        WXL_CHECK(Is(table.String(*three, "Tags", 0), "first"));
        WXL_CHECK(Is(table.String(*copy, "Name"), "third"));

        WXL_CHECK(table.String(*two, "Tags", 1) == nullptr);  // offset outside the string blocks
        WXL_CHECK(table.String(*one, "Tags", 2) == nullptr);  // element out of range
        WXL_CHECK(table.String(*one, "Value") == nullptr);    // an 8-bit field holds no string
        WXL_CHECK(table.String(*one, "Missing") == nullptr);
        WXL_CHECK(table.Value(*one, "Value") == 42);
    }
}

int main()
{
    TestWdc5Strings();
    std::printf("strings: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
