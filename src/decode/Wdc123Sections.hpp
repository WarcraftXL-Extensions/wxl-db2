// SPDX-License-Identifier: GPL-3.0-or-later
// A WDC1/2/3 file split into its blocks: field metadata, pallet and common data, and sections.

#pragma once

#include "Wdc123Format.hpp"

#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace wxl_db2::wdc123
{
    /// One section's blocks, as pointers into the file.
    struct Section
    {
        const uint8_t* records = nullptr; // null when the records go through the offset map
        uint32_t recordCount = 0;
        uint32_t recordsFileOffset = 0;
        uint32_t stringFileOffset = 0;
        uint32_t stringSize = 0;
        const uint32_t* idList = nullptr;
        uint32_t idListCount = 0;
        std::vector<std::pair<uint32_t, uint32_t>> copyTable; // new id, source id
        std::vector<std::pair<uint32_t, uint16_t>> offsetMap; // file offset, size
        std::vector<uint32_t> offsetMapIds;                   // WDC3: one id per offset-map entry
        std::unordered_map<uint32_t, uint32_t> relationship;  // record index -> foreign id
        uint32_t stringBaseInBlob = 0;                        // where its strings start in the joined table
    };

    struct Parsed
    {
        uint32_t version = 0; // 1, 2 or 3
        uint32_t recordSize = 0;
        uint32_t totalFieldCount = 0;
        uint16_t idIndex = 0;
        int32_t minId = 0;
        const FieldStructure* fieldStruct = nullptr;
        const FieldStorageInfo* fieldInfo = nullptr;
        uint32_t fieldInfoCount = 0;
        bool hasIdList = false; // ids come from section id lists, not from a field
        const uint8_t* palletData = nullptr;
        const uint8_t* commonData = nullptr;
        std::vector<Section> sections;
    };

    /// Splits a file by its magic; false for another format or a file shorter than its header.
    bool Parse(const uint8_t* data, uint32_t size, Parsed& out);
}
