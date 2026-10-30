// SPDX-License-Identifier: GPL-3.0-or-later
// Reads the string fields of small WDC5 and WDC3 tables built in memory.

#include "decode/Wdc123Decode.hpp"
#include "decode/Wdc123Format.hpp"
#include "decode/Wdc5Format.hpp"
#include "table/Db2Table.hpp"

#include "TestFile.hpp"

#include <cstddef>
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

    // WDC3 path tables: {ID, Path} in two sections, then {ID, Path, Value} with an offset map.
    struct PathRow
    {
        uint32_t id;
        uint32_t path;
    };

    struct SparseRow
    {
        uint32_t id;
        uint32_t path;
        uint16_t value;
    };

    constexpr uint32_t kPathRowSlots[] = { offsetof(PathRow, path) };
    constexpr uint32_t kSparseRowSlots[] = { offsetof(SparseRow, path) };
    constexpr uint32_t kPathRecordBytes = 8;
    const char kPaths0[] = "\0a.blp\0b.m2"; // "a.blp" at 1, "b.m2" at 7
    const char kPaths1[] = "\0c.blp";        // "c.blp" at 1

    size_t PutWdc3Header(Bytes& b, uint32_t fieldCount, uint32_t recordSize, uint16_t flags, uint32_t sections)
    {
        wdc123::Wdc23Header header{};
        header.magic = wdc123::kMagicWdc3;
        header.fieldCount = header.totalFieldCount = fieldCount;
        header.recordSize = recordSize;
        header.flags = flags;
        header.fieldStorageInfoSize = fieldCount * sizeof(wdc123::FieldStorageInfo);
        header.sectionCount = sections;
        return b.Put(header);
    }

    void PutUncompressedField(Bytes& b, uint16_t offsetBits, uint16_t sizeBits)
    {
        const auto none = static_cast<uint32_t>(wdc123::StorageType::None);
        b.Put(wdc123::FieldStorageInfo{ offsetBits, sizeBits, 0, none, 0, 0, 0 });
    }

    /// A path record: the distance from its Path field to `target` in the all-sections blob, 0 for none.
    void PutPathRecord(Bytes& b, uint32_t record, uint32_t id, uint32_t target)
    {
        b.Put(id);
        b.Put(target ? target - (record * kPathRecordBytes + sizeof(uint32_t)) : 0u);
    }

    std::vector<uint8_t> BuildWdc3Paths()
    {
        constexpr uint32_t kRecords = 3;
        const uint32_t paths1At = kRecords * kPathRecordBytes + static_cast<uint32_t>(sizeof(kPaths0));
        Bytes b;
        PutWdc3Header(b, 2, kPathRecordBytes, 0, 2);
        wdc123::Wdc3Section first{};
        first.recordCount = 2;
        first.stringTableSize = sizeof(kPaths0);
        wdc123::Wdc3Section second{};
        second.recordCount = 1;
        second.stringTableSize = sizeof(kPaths1);
        const size_t firstAt = b.Put(first);
        const size_t secondAt = b.Put(second);
        b.Put(wdc123::FieldStructure{ 0, 0 });
        b.Put(wdc123::FieldStructure{ 0, 4 });
        PutUncompressedField(b, 0, 32);
        PutUncompressedField(b, 32, 32);

        first.fileOffset = b.Size();
        b.PutAt(firstAt, first);
        PutPathRecord(b, 0, 10, kRecords * kPathRecordBytes + 7);
        PutPathRecord(b, 1, 11, 0);
        b.PutBytes(kPaths0, sizeof(kPaths0));
        second.fileOffset = b.Size();
        b.PutAt(secondAt, second);
        PutPathRecord(b, 2, 12, paths1At + 1);
        b.PutBytes(kPaths1, sizeof(kPaths1));
        return b.data;
    }

    std::vector<uint8_t> BuildWdc3Sparse()
    {
        const char first[] = "\x05\0\0\0x\\one.m2\0\x34\x12";  // id 5, "x\one.m2", 0x1234
        const char second[] = "\x06\0\0\0\0\x78\x56";             // id 6, "", 0x5678
        Bytes b;
        PutWdc3Header(b, 3, 0, wdc123::kFlagOffsetMap, 1);
        wdc123::Wdc3Section section{};
        section.offsetMapIdCount = 2;
        const size_t sectionAt = b.Put(section);
        b.Put(wdc123::FieldStructure{ 0, 0 });
        b.Put(wdc123::FieldStructure{ 0, 4 });
        b.Put(wdc123::FieldStructure{ 16, 8 });
        PutUncompressedField(b, 0, 32);
        PutUncompressedField(b, 32, 32);
        PutUncompressedField(b, 64, 16);

        section.fileOffset = b.Size();
        const uint32_t firstAt = b.Size();
        b.PutBytes(first, sizeof(first) - 1);
        const uint32_t secondAt = b.Size();
        b.PutBytes(second, sizeof(second) - 1);
        section.offsetRecordsEnd = b.Size();
        b.PutAt(sectionAt, section);
        b.Put(firstAt); // offset map: file offset, size
        b.Put(static_cast<uint16_t>(sizeof(first) - 1));
        b.Put(secondAt);
        b.Put(static_cast<uint16_t>(sizeof(second) - 1));
        b.Put(uint32_t{ 5 }); // offset-map ids
        b.Put(uint32_t{ 6 });
        return b.data;
    }

    template <class Row>
    const Row* RowOf(const wdc123::Decoded& decoded, size_t index)
    {
        return decoded.rowSize == sizeof(Row) && index < decoded.ids.size()
                   ? reinterpret_cast<const Row*>(decoded.records.data() + index * sizeof(Row))
                   : nullptr;
    }

    void TestWdc3Strings()
    {
        const std::vector<uint8_t> bytes = BuildWdc3Paths();
        wdc123::Decoded decoded;
        WXL_CHECK(wdc123::Decode(bytes.data(), static_cast<uint32_t>(bytes.size()), decoded, kPathRowSlots));
        const PathRow* rows[] = { RowOf<PathRow>(decoded, 0), RowOf<PathRow>(decoded, 1), RowOf<PathRow>(decoded, 2) };
        WXL_CHECK(rows[0] && rows[1] && rows[2]);
        if (!rows[0] || !rows[1] || !rows[2]) return;
        WXL_CHECK(rows[0]->id == 10 && std::string(decoded.strings.data() + rows[0]->path) == "b.m2");
        WXL_CHECK(rows[1]->id == 11 && std::string(decoded.strings.data() + rows[1]->path).empty());
        WXL_CHECK(rows[2]->id == 12 && std::string(decoded.strings.data() + rows[2]->path) == "c.blp");
    }

    void TestWdc3InlineStrings()
    {
        const std::vector<uint8_t> bytes = BuildWdc3Sparse();
        wdc123::Decoded decoded;
        WXL_CHECK(wdc123::Decode(bytes.data(), static_cast<uint32_t>(bytes.size()), decoded, kSparseRowSlots));
        const SparseRow* first = RowOf<SparseRow>(decoded, 0);
        const SparseRow* second = RowOf<SparseRow>(decoded, 1);
        WXL_CHECK(first && second);
        if (!first || !second) return;
        WXL_CHECK(first->id == 5 && std::string(decoded.strings.data() + first->path) == "x\\one.m2");
        WXL_CHECK(first->value == 0x1234);
        WXL_CHECK(second->id == 6 && std::string(decoded.strings.data() + second->path).empty());
        WXL_CHECK(second->value == 0x5678);

        std::vector<uint8_t> unterminated = bytes;
        unterminated[unterminated.size() - 2 * sizeof(uint32_t) - 2] = 4; // the second record ends inside its string
        const auto size = static_cast<uint32_t>(unterminated.size());
        WXL_CHECK(!wdc123::Decode(unterminated.data(), size, decoded, kSparseRowSlots));
    }
}

int main()
{
    TestWdc5Strings();
    TestWdc3Strings();
    TestWdc3InlineStrings();
    std::printf("strings: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
