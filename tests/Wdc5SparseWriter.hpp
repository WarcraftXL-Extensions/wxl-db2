// SPDX-License-Identifier: GPL-3.0-or-later
// Made-up sparse WDC5 files for the tests: records reached through an offset map, strings inline, each record padded
// to 4 bytes, id lists, copy tables, relationship maps in both orders, sections under a key, ids without a record.

#pragma once

#include "decode/Wdc5Format.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace test::sparsew
{
    struct Field
    {
        uint8_t bytes = 4;     // each element's bytes (strings: ignored, 4 in the fixed layout)
        uint16_t elements = 1;
        bool string = false;
    };

    struct Row
    {
        uint32_t id = 0;
        std::vector<uint32_t> values;   // every integer element, in file order
        std::vector<std::string> texts; // every string element, in file order
        uint32_t parent = 0;            // non-zero: an entry of the relationship map
        bool absent = false;            // an id of the offset map without a record (size 0)
    };

    struct Section
    {
        std::vector<Row> rows;
        std::vector<std::pair<uint32_t, uint32_t>> copies; // destination id, source id
        uint64_t key = 0;     // non-zero: under a key
        bool zeroed = false;  // the key unknown: records and offset map written as zero, as 12.1.7 ships them
    };

    struct Options
    {
        uint16_t flags = wxl_db2::wdc5::kFlagSparse | wxl_db2::wdc5::kFlagNonInlineId;
        bool idList = true;      // the id list beside the offset map's ids
        uint16_t idIndex = 0;
        uint32_t recordSize = 0; // the header's record_size; 0: the fixed layout's
    };

    inline void Put(std::vector<uint8_t>& to, const void* p, size_t n)
    {
        to.insert(to.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n);
    }

    /// One record's bytes: each field from the one before, a string up to and with its NUL, then zeros up to 4 bytes.
    inline std::vector<uint8_t> Record(const std::vector<Field>& fields, const Row& row)
    {
        std::vector<uint8_t> out;
        size_t value = 0, text = 0;
        for (const Field& f : fields)
            for (uint16_t e = 0; e < f.elements; ++e)
            {
                if (f.string)
                {
                    const std::string& s = text < row.texts.size() ? row.texts[text] : std::string();
                    ++text;
                    Put(out, s.c_str(), s.size() + 1);
                    continue;
                }
                const uint32_t v = value < row.values.size() ? row.values[value] : 0;
                ++value;
                Put(out, &v, f.bytes);
            }
        while (out.size() % 4) out.push_back(0);
        return out;
    }

    inline std::vector<uint8_t> Write(uint32_t layout, const std::vector<Field>& fields, const std::vector<Section>& sections,
                                      const Options& options = {})
    {
        using namespace wxl_db2::wdc5;
        Header h{};
        h.magic = kMagic;
        h.schemaVersion = 5;
        h.fieldCount = static_cast<uint32_t>(fields.size());
        h.layoutHash = layout;
        h.flags = options.flags;
        h.idIndex = options.idIndex;
        h.totalFieldCount = h.fieldCount;
        h.sectionCount = static_cast<uint32_t>(sections.size());
        h.fieldStorageInfoSize = h.fieldCount * sizeof(ColumnMeta);

        std::vector<uint8_t> meta;
        uint32_t position = 0;
        for (const Field& f : fields)
        {
            const uint32_t bytes = f.string ? 4 : f.bytes;
            FieldMeta fm{static_cast<int16_t>(32 - bytes * 8), static_cast<uint16_t>(position)};
            Put(meta, &fm, sizeof fm);
            position += bytes * f.elements;
        }
        h.recordSize = options.recordSize ? options.recordSize : position;
        position = 0;
        for (const Field& f : fields)
        {
            const uint32_t bytes = f.string ? 4 : f.bytes;
            ColumnMeta cm{static_cast<uint16_t>(position * 8), static_cast<uint16_t>(bytes * 8 * f.elements), 0, 0, 0, 0, 0};
            Put(meta, &cm, sizeof cm);
            position += bytes * f.elements;
        }
        for (const Section& s : sections)
            if (s.key)
            {
                const uint32_t n = static_cast<uint32_t>(s.rows.size());
                Put(meta, &n, 4);
                for (const Row& r : s.rows) Put(meta, &r.id, 4);
            }

        const size_t dataStart = sizeof(Header) + sections.size() * sizeof(SectionHeader) + meta.size();
        std::vector<uint8_t> body;
        std::vector<SectionHeader> heads;
        for (const Section& s : sections)
        {
            SectionHeader sh{};
            sh.tactKeyLookup = s.key;
            sh.fileOffset = static_cast<uint32_t>(dataStart + body.size());
            sh.recordCount = static_cast<uint32_t>(s.rows.size());
            sh.offsetMapIdCount = sh.recordCount;
            sh.copyTableCount = static_cast<uint32_t>(s.copies.size());
            h.recordCount += sh.recordCount;

            std::vector<std::pair<uint32_t, uint16_t>> map;
            for (const Row& r : s.rows)
            {
                if (r.absent)
                {
                    map.emplace_back(0, 0);
                    continue;
                }
                std::vector<uint8_t> rec = Record(fields, r);
                if (s.zeroed) std::memset(rec.data(), 0, rec.size());
                map.emplace_back(s.zeroed ? 0u : static_cast<uint32_t>(dataStart + body.size()),
                                 s.zeroed ? uint16_t{0} : static_cast<uint16_t>(rec.size()));
                Put(body, rec.data(), rec.size());
            }
            sh.offsetRecordsEnd = static_cast<uint32_t>(dataStart + body.size());

            if (options.idList)
            {
                for (const Row& r : s.rows) Put(body, &r.id, 4);
                sh.idListSize = sh.recordCount * 4;
            }
            for (const auto& [to, from] : s.copies) Put(body, &to, 4), Put(body, &from, 4);
            for (const auto& [offset, size] : map) Put(body, &offset, 4), Put(body, &size, 2);

            std::vector<uint8_t> relations;
            uint32_t count = 0, low = 0xFFFFFFFFu, high = 0;
            for (uint32_t i = 0; i < s.rows.size(); ++i)
                if (s.rows[i].parent)
                {
                    const uint32_t key = (options.flags & kFlagSecondaryKey) ? s.rows[i].id : i;
                    Put(relations, &s.rows[i].parent, 4), Put(relations, &key, 4);
                    ++count, low = s.rows[i].parent < low ? s.rows[i].parent : low, high = s.rows[i].parent > high ? s.rows[i].parent : high;
                }
            std::vector<uint8_t> relationBlock;
            if (count)
            {
                Put(relationBlock, &count, 4), Put(relationBlock, &low, 4), Put(relationBlock, &high, 4);
                Put(relationBlock, relations.data(), relations.size());
            }
            sh.relationshipDataSize = static_cast<uint32_t>(relationBlock.size());

            std::vector<uint8_t> mapIds;
            for (const Row& r : s.rows) Put(mapIds, &r.id, 4);
            if (options.flags & kFlagSecondaryKey)
                Put(body, mapIds.data(), mapIds.size()), Put(body, relationBlock.data(), relationBlock.size());
            else
                Put(body, relationBlock.data(), relationBlock.size()), Put(body, mapIds.data(), mapIds.size());
            heads.push_back(sh);
        }

        std::vector<uint8_t> file;
        Put(file, &h, sizeof h);
        for (const SectionHeader& sh : heads) Put(file, &sh, sizeof sh);
        Put(file, meta.data(), meta.size());
        Put(file, body.data(), body.size());
        return file;
    }
}
