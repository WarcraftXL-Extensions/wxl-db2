// SPDX-License-Identifier: GPL-3.0-or-later
// Made-up WDC5 files for the tests: uncompressed fields, id lists, copy tables, string blocks, keyed sections.

#pragma once

#include "decode/Wdc5Format.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace test::wdc5w
{
    struct Row
    {
        uint32_t id = 0;
        std::vector<uint32_t> values;           // every field's elements in file order
        std::map<size_t, std::string> texts;    // element index -> its string (a string field's element)
        uint32_t parent = 0;                    // non-zero: the row's entry of the section's relationship block
    };

    struct Section
    {
        std::vector<Row> rows;
        std::vector<std::pair<uint32_t, uint32_t>> copies;   // destination id, source id
        uint64_t key = 0;     // non-zero: under a key
        bool zeroed = false;  // the key unknown: the records written as zero
    };

    /// `widths[f]` is each element's width in bits (8, 16 or 32) of field f.
    inline std::vector<uint8_t> Write(uint32_t layout, const std::vector<uint16_t>& shapes,
                                      const std::vector<uint8_t>& widths, const std::vector<Section>& sections)
    {
        using namespace wxl_db2::wdc5;
        std::vector<uint32_t> bitAt, firstElement;
        uint32_t bits = 0, elements = 0;
        for (size_t f = 0; f < shapes.size(); ++f)
            bitAt.push_back(bits), firstElement.push_back(elements), bits += widths[f] * shapes[f], elements += shapes[f];
        const uint32_t recordSize = (bits + 7) / 8;

        uint32_t totalRecords = 0;
        for (const Section& s : sections)
            totalRecords += static_cast<uint32_t>(s.rows.size());
        const uint64_t recordBlob = uint64_t(totalRecords) * recordSize;

        Header h{};
        h.magic = kMagic;
        h.schemaVersion = 5;
        h.recordCount = totalRecords;
        h.fieldCount = static_cast<uint32_t>(shapes.size());
        h.recordSize = recordSize;
        h.layoutHash = layout;
        h.flags = kFlagNonInlineId;
        h.totalFieldCount = h.fieldCount;
        h.sectionCount = static_cast<uint32_t>(sections.size());
        h.fieldStorageInfoSize = h.fieldCount * sizeof(ColumnMeta);

        std::vector<uint8_t> meta;
        auto put = [](std::vector<uint8_t>& to, const void* p, size_t n) {
            to.insert(to.end(), static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + n);
        };
        for (size_t f = 0; f < shapes.size(); ++f)
        {
            FieldMeta fm{static_cast<int16_t>(32 - widths[f]), static_cast<uint16_t>(bitAt[f] / 8)};
            put(meta, &fm, sizeof fm);
        }
        for (size_t f = 0; f < shapes.size(); ++f)
        {
            ColumnMeta cm{static_cast<uint16_t>(bitAt[f]), static_cast<uint16_t>(widths[f] * shapes[f]), 0, 0, 0, 0, 0};
            put(meta, &cm, sizeof cm);
        }
        for (const Section& s : sections)
            if (s.key)
            {
                const uint32_t n = static_cast<uint32_t>(s.rows.size());
                put(meta, &n, 4);
                for (const Row& r : s.rows)
                    put(meta, &r.id, 4);
            }

        // The string blocks first, so the record fields can hold their distances.
        std::vector<std::string> blocks(sections.size());
        std::vector<std::vector<std::map<size_t, uint32_t>>> textAt(sections.size());
        uint64_t stringBase = 0;
        std::vector<uint64_t> sectionString;
        for (size_t k = 0; k < sections.size(); ++k)
        {
            sectionString.push_back(stringBase);
            for (const Row& r : sections[k].rows)
            {
                textAt[k].emplace_back();
                for (const auto& [element, text] : r.texts)
                    if (!text.empty())
                        textAt[k].back()[element] = static_cast<uint32_t>(blocks[k].size()), blocks[k] += text, blocks[k] += '\0';
            }
            stringBase += blocks[k].size();
        }

        std::vector<uint8_t> body;
        std::vector<SectionHeader> heads;
        const size_t dataStart = sizeof(Header) + sections.size() * sizeof(SectionHeader) + meta.size();
        uint32_t recordIndex = 0;
        for (size_t k = 0; k < sections.size(); ++k)
        {
            const Section& s = sections[k];
            SectionHeader sh{};
            sh.tactKeyLookup = s.key;
            sh.fileOffset = static_cast<uint32_t>(dataStart + body.size());
            sh.recordCount = static_cast<uint32_t>(s.rows.size());
            sh.stringTableSize = static_cast<uint32_t>(blocks[k].size());
            sh.idListSize = sh.recordCount * 4;
            sh.copyTableCount = static_cast<uint32_t>(s.copies.size());
            for (size_t r = 0; r < s.rows.size(); ++r, ++recordIndex)
            {
                std::vector<uint8_t> rec(recordSize, 0);
                for (size_t f = 0; f < shapes.size(); ++f)
                    for (uint32_t e = 0; e < shapes[f]; ++e)
                    {
                        const size_t flat = firstElement[f] + e;
                        uint32_t v = flat < s.rows[r].values.size() ? s.rows[r].values[flat] : 0;
                        const auto t = textAt[k][r].find(flat);
                        if (s.rows[r].texts.count(flat))
                            v = t == textAt[k][r].end() ? 0 : static_cast<uint32_t>(
                                recordBlob + sectionString[k] + t->second - (uint64_t(recordIndex) * recordSize + bitAt[f] / 8 + e * 4));
                        const uint32_t at = bitAt[f] + e * widths[f];
                        for (uint32_t b = 0; b < widths[f]; ++b)
                            if ((v >> b) & 1u)
                                rec[(at + b) / 8] |= uint8_t(1u << ((at + b) % 8));
                    }
                if (s.zeroed)
                    std::memset(rec.data(), 0, rec.size());
                put(body, rec.data(), rec.size());
            }
            put(body, blocks[k].data(), blocks[k].size());
            for (const Row& r : s.rows)
                put(body, &r.id, 4);
            for (const auto& [to, from] : s.copies)
                put(body, &to, 4), put(body, &from, 4);
            // The relationship block: a count and the parents' range, then {parent, row index in the section}.
            std::vector<uint8_t> relations;
            uint32_t related = 0, low = 0xFFFFFFFFu, high = 0;
            for (uint32_t r = 0; r < s.rows.size(); ++r)
                if (s.rows[r].parent)
                {
                    put(relations, &s.rows[r].parent, 4), put(relations, &r, 4);
                    ++related, low = std::min(low, s.rows[r].parent), high = std::max(high, s.rows[r].parent);
                }
            if (related)
            {
                std::vector<uint8_t> block;
                put(block, &related, 4), put(block, &low, 4), put(block, &high, 4);
                put(block, relations.data(), relations.size());
                sh.relationshipDataSize = static_cast<uint32_t>(block.size());
                put(body, block.data(), block.size());
            }
            heads.push_back(sh);
        }

        std::vector<uint8_t> file;
        put(file, &h, sizeof h);
        for (const SectionHeader& sh : heads)
            put(file, &sh, sizeof sh);
        put(file, meta.data(), meta.size());
        put(file, body.data(), body.size());
        return file;
    }
}
