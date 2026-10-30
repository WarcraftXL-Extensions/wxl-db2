// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes small WDC5 and WDC3 tables built in memory and checks what the lookups return.

#include "decode/Wdc123Decode.hpp"
#include "decode/Wdc123Format.hpp"
#include "decode/Wdc5Format.hpp"
#include "table/Db2Table.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#define WXL_CHECK(cond)                                                     \
    do                                                                      \
    {                                                                       \
        if (!(cond))                                                        \
        {                                                                   \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            ++g_failures;                                                   \
        }                                                                   \
    } while (0)

namespace
{
    using namespace wxl_db2;

    int g_failures = 0;

    /// A file under construction.
    struct Bytes
    {
        std::vector<uint8_t> data;

        template <class T>
        size_t Put(const T& value)
        {
            const size_t at = data.size();
            data.resize(at + sizeof(T));
            std::memcpy(data.data() + at, &value, sizeof(T));
            return at;
        }

        template <class T>
        void PutAt(size_t at, const T& value) { std::memcpy(data.data() + at, &value, sizeof(T)); }

        void PutBytes(const void* bytes, size_t size)
        {
            const auto* p = static_cast<const uint8_t*>(bytes);
            data.insert(data.end(), p, p + size);
        }

        uint32_t Size() const { return static_cast<uint32_t>(data.size()); }
    };

    // WDC5 sample: ID (32 bits), Value (8 bits), Kind (common data), Color (pallet array of 2).
    constexpr uint32_t kLayoutHash = 0x1234ABCDu;
    constexpr uint32_t kWdc5RecordBytes = 6; // 32 + 8 + 1 bits

    void PutWdc5Record(Bytes& out, uint32_t id, uint8_t value, uint8_t colorEntry)
    {
        uint8_t record[kWdc5RecordBytes]{};
        std::memcpy(record, &id, sizeof(id));
        record[4] = value;
        record[5] = colorEntry;
        out.PutBytes(record, sizeof(record));
    }

    std::vector<uint8_t> BuildWdc5()
    {
        using C = wdc5::Compression;
        Bytes b;
        wdc5::Header header{};
        header.magic = wdc5::kMagic;
        header.recordCount = 3;
        header.fieldCount = 4;
        header.recordSize = kWdc5RecordBytes;
        header.layoutHash = kLayoutHash;
        header.tableHash = 0x55u;
        header.sectionCount = 1;
        b.Put(header);

        wdc5::SectionHeader section{};
        section.recordCount = 3;
        section.copyTableCount = 1;
        section.relationshipDataSize = 3 * sizeof(uint32_t) + sizeof(wdc5::ReferenceEntry);
        const size_t sectionAt = b.Put(section);

        b.Put(wdc5::FieldMeta{ 0, 0 });
        b.Put(wdc5::FieldMeta{ 24, 4 });
        b.Put(wdc5::FieldMeta{ 32, 5 });
        b.Put(wdc5::FieldMeta{ 31, 5 });
        b.Put(wdc5::ColumnMeta{ 0, 32, 0, static_cast<uint32_t>(C::None), 0, 0, 0 });
        b.Put(wdc5::ColumnMeta{ 32, 8, 0, static_cast<uint32_t>(C::Immediate), 0, 8, 0 });
        b.Put(wdc5::ColumnMeta{ 40, 0, 8, static_cast<uint32_t>(C::Common), 7, 0, 0 });
        b.Put(wdc5::ColumnMeta{ 40, 1, 16, static_cast<uint32_t>(C::PalletArray), 0, 1, 2 });
        for (uint32_t v : { 10u, 11u, 20u, 21u }) b.Put(v); // Color pallet: entries {10, 11} and {20, 21}
        b.Put(uint32_t{ 2 });                              // Kind: id 2 -> 9, others 7
        b.Put(uint32_t{ 9 });

        section.fileOffset = b.Size();
        b.PutAt(sectionAt, section);
        PutWdc5Record(b, 1, 100, 0);
        PutWdc5Record(b, 2, 200, 1);
        PutWdc5Record(b, 3, 255, 0);
        b.Put(uint32_t{ 50 }); // copy table: 50 copies 2
        b.Put(uint32_t{ 2 });
        b.Put(uint32_t{ 1 });  // relationships: count, min id, max id
        b.Put(uint32_t{ 777 });
        b.Put(uint32_t{ 777 });
        b.Put(wdc5::ReferenceEntry{ 777, 1 }); // record 1 -> parent 777
        return b.data;
    }

    constexpr Field kFields[] = { { "ID" }, { "Value" }, { "Kind" }, { "Color", 2 } };
    constexpr Relation kRelations[] = {
        { "Parent", RelationSource::ParentId, {}, 0, "parent" },
        { "ColorKey", RelationSource::Field, "Color", 1, "parent" },
    };
    constexpr Definition kDefinition{ "sample", "sample.db2", kLayoutHash, kFields, kRelations };

    void TestWdc5Table()
    {
        const std::vector<uint8_t> bytes = BuildWdc5();
        Table table;
        std::string error;
        WXL_CHECK(table.LoadBytes(kDefinition, bytes.data(), bytes.size(), &error));
        if (!error.empty()) std::printf("wdc5: %s\n", error.c_str());

        WXL_CHECK(table.Rows().size() == 4);
        WXL_CHECK(table.LayoutHash() == kLayoutHash);
        WXL_CHECK(table.TableHash() == 0x55u);
        WXL_CHECK(table.ElementCount("Color") == 2);
        WXL_CHECK(table.FieldIndex("Missing") == kMissingField);

        const wdc5::Row* one = table.Find(1);
        const wdc5::Row* two = table.Find(2);
        const wdc5::Row* three = table.Find(3);
        const wdc5::Row* copy = table.Find(50);
        WXL_CHECK(one && two && three && copy);
        if (!one || !two || !three || !copy) return;
        WXL_CHECK(table.Value(*one, "Value") == 100);
        WXL_CHECK(table.Value(*three, "Value") == 255);
        WXL_CHECK(table.Value(*one, "Kind") == 7);
        WXL_CHECK(table.Value(*two, "Kind") == 9);
        WXL_CHECK(table.Value(*one, "Color", 0) == 10 && table.Value(*one, "Color", 1) == 11);
        WXL_CHECK(table.Value(*two, "Color", 0) == 20 && table.Value(*two, "Color", 1) == 21);
        WXL_CHECK(table.Value(*one, "Color", 2) == 0);
        WXL_CHECK(table.Value(*one, "Missing") == 0);
        WXL_CHECK(two->parentId == 777 && one->parentId == 0);
        WXL_CHECK(table.RelationKey(*two, "Parent") == 777);
        WXL_CHECK(table.RelationKey(*two, "ColorKey") == 21);
        WXL_CHECK(table.RelationKey(*two, "Missing") == 0);
        WXL_CHECK(copy->values == two->values && copy->parentId == 777);
    }

    void TestWdc5Refusals()
    {
        std::vector<uint8_t> bytes = BuildWdc5();
        std::string error;
        Table table;

        Definition wrongHash = kDefinition;
        wrongHash.layoutHash = kLayoutHash + 1;
        WXL_CHECK(!table.LoadBytes(wrongHash, bytes.data(), bytes.size(), &error));
        WXL_CHECK(error == "WDC5: layout hash does not match the compiled schema");

        Definition tooFew = kDefinition;
        tooFew.fields = std::span(kFields).first(3);
        tooFew.relations = {};
        WXL_CHECK(!table.LoadBytes(tooFew, bytes.data(), bytes.size(), &error));
        WXL_CHECK(error == "WDC5: physical field count does not match the compiled schema");

        WXL_CHECK(!table.LoadBytes(kDefinition, bytes.data(), bytes.size() - 10, &error));
        WXL_CHECK(error == "WDC5: truncated relationship header");

        bytes[0] = 'X';
        WXL_CHECK(!table.LoadBytes(kDefinition, bytes.data(), bytes.size(), &error));
        WXL_CHECK(error == "WDC5: invalid magic");
    }

    void TestValidateDefinitions()
    {
        constexpr Field kParentFields[] = { { "Name" } };
        const Definition both[] = { kDefinition, { "parent", "parent.db2", 0, kParentFields } };
        std::string error;
        WXL_CHECK(ValidateDefinitions(both, &error));
        WXL_CHECK(!ValidateDefinitions(std::span(both).first(1), &error));
        WXL_CHECK(error == "DB2: relation target table parent is not declared");
    }

    // WDC3 sample: ids from the id list, a string column, a 16-bit column and a copy table.
    struct PathRecord
    {
        int32_t id;
        uint32_t path;
        uint16_t value;
    };

    std::vector<uint8_t> BuildWdc3()
    {
        using namespace wdc123;
        constexpr uint32_t kRecordBytes = 6; // u32 string offset + u16
        const char strings[] = "\0a\\b.blp\0c.m2"; // "a\b.blp" at 1, "c.m2" at 9

        Bytes b;
        Wdc23Header header{};
        header.magic = kMagicWdc3;
        header.recordCount = 2;
        header.fieldCount = 2;
        header.recordSize = kRecordBytes;
        header.stringTableSize = sizeof(strings);
        header.totalFieldCount = 2;
        header.fieldStorageInfoSize = 2 * sizeof(FieldStorageInfo);
        header.sectionCount = 1;
        b.Put(header);

        Wdc3Section section{};
        section.recordCount = 2;
        section.stringTableSize = sizeof(strings);
        section.idListSize = 2 * kIdBytes;
        section.copyTableCount = 1;
        const size_t sectionAt = b.Put(section);

        b.Put(FieldStructure{ 0, 0 });  // 4 bytes
        b.Put(FieldStructure{ 16, 4 }); // 2 bytes
        b.Put(FieldStorageInfo{ 0, 32, 0, static_cast<uint32_t>(StorageType::None), 0, 0, 0 });
        b.Put(FieldStorageInfo{ 32, 16, 0, static_cast<uint32_t>(StorageType::None), 0, 0, 0 });

        section.fileOffset = b.Size();
        b.PutAt(sectionAt, section);
        // A WDC3 string offset counts from the field's own position in the file.
        const uint32_t stringsAt = section.fileOffset + 2 * kRecordBytes;
        b.Put(uint32_t{ stringsAt + 1 - b.Size() });
        b.Put(uint16_t{ 0x1111 });
        b.Put(uint32_t{ stringsAt + 9 - b.Size() });
        b.Put(uint16_t{ 0x2222 });
        b.PutBytes(strings, sizeof(strings));
        b.Put(uint32_t{ 10 }); // id list
        b.Put(uint32_t{ 20 });
        b.Put(uint32_t{ 30 }); // copy table: 30 copies 10
        b.Put(uint32_t{ 10 });
        return b.data;
    }

    void TestWdc3Decode()
    {
        const std::vector<uint8_t> bytes = BuildWdc3();
        const uint32_t stringColumns[] = { 0 };
        wdc123::Decoded decoded;
        WXL_CHECK(wdc123::Decode(bytes.data(), static_cast<uint32_t>(bytes.size()), decoded, stringColumns, 1));
        WXL_CHECK(decoded.rowSize == sizeof(PathRecord));
        WXL_CHECK(!decoded.hasRelationship);
        WXL_CHECK((decoded.ids == std::vector<int32_t>{ 10, 20, 30 }));
        if (decoded.rowSize != sizeof(PathRecord) || decoded.ids.size() != 3) return;

        PathRecord rows[3];
        std::memcpy(rows, decoded.records.data(), sizeof(rows));
        WXL_CHECK(rows[0].id == 10 && rows[1].id == 20);
        WXL_CHECK(std::string(decoded.strings.data() + rows[0].path) == "a\\b.blp");
        WXL_CHECK(std::string(decoded.strings.data() + rows[1].path) == "c.m2");
        WXL_CHECK(rows[0].value == 0x1111 && rows[1].value == 0x2222);
        WXL_CHECK(rows[2].path == rows[0].path && rows[2].value == rows[0].value);

        wdc123::Decoded refused;
        const uint8_t notATable[] = { 'W', 'D', 'C', '9', 0, 0, 0, 0 };
        WXL_CHECK(!wdc123::Decode(notATable, sizeof(notATable), refused, nullptr, 0));
    }
}

int main()
{
    TestWdc5Table();
    TestWdc5Refusals();
    TestValidateDefinitions();
    TestWdc3Decode();
    std::printf("decode: %d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
