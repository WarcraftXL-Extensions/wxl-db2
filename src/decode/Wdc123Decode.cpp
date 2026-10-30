// SPDX-License-Identifier: GPL-3.0-or-later
// WDC1/2/3 decoding: joins the string tables, decodes every record, then appends the copies.

#include "Wdc123Decode.hpp"

#include "Wdc123Fields.hpp"

#include <cstring>
#include <unordered_map>

namespace wxl_db2::wdc123
{
    namespace
    {
        void JoinStrings(const uint8_t* data, Parsed& parsed, Decoded& out)
        {
            for (Section& sec : parsed.sections)
            {
                sec.stringBaseInBlob = static_cast<uint32_t>(out.strings.size());
                if (!sec.stringSize) continue;
                const char* table = reinterpret_cast<const char*>(data + sec.stringFileOffset);
                out.strings.insert(out.strings.end(), table, table + sec.stringSize);
            }
            if (out.strings.empty()) out.strings.push_back('\0');
        }

        /// Rebases the string offsets of one decoded record onto the joined string table.
        void RebaseStrings(const Parsed& parsed, const std::vector<FieldMeta>& fields, const Section& sec,
                           uint32_t recordIndex, const uint32_t* stringColumns, uint32_t stringColumnCount,
                           char* decoded)
        {
            for (uint32_t c = 0; c < stringColumnCount; ++c)
            {
                const uint32_t f = stringColumns[c];
                if (f >= fields.size() || fields[f].isInlineId) continue;
                char* dst = decoded + fields[f].outByteOffset;
                uint32_t raw;
                std::memcpy(&raw, dst, sizeof(raw));
                if (raw == 0) continue;

                uint32_t rebased = raw + sec.stringBaseInBlob;
                if (parsed.version >= 2)
                {
                    // WDC2+ offsets count from the field's own position in the file.
                    const uint32_t fieldFilePos =
                        sec.recordsFileOffset + recordIndex * parsed.recordSize + fields[f].fieldOffsetBits / 8;
                    rebased = raw + fieldFilePos - sec.stringFileOffset + sec.stringBaseInBlob;
                }
                std::memcpy(dst, &rebased, sizeof(rebased));
            }
        }

        int32_t RecordId(const Parsed& parsed, const std::vector<FieldMeta>& fields, const Section& sec,
                         const uint8_t* record, uint32_t index)
        {
            if (sec.offsetMap.empty()) return ResolveId(parsed, fields, sec, record, index);
            if (!sec.offsetMapIds.empty()) return static_cast<int32_t>(sec.offsetMapIds[index]);
            return parsed.minId + static_cast<int32_t>(index);
        }

        /// Each copy-table entry duplicates an existing record under a new id.
        void AppendCopies(const Parsed& parsed, const std::unordered_map<int32_t, uint32_t>& rowById, Decoded& out)
        {
            for (const Section& sec : parsed.sections)
            {
                for (const auto& [newId, sourceId] : sec.copyTable)
                {
                    const auto it = rowById.find(static_cast<int32_t>(sourceId));
                    if (it == rowById.end()) continue;
                    const size_t sourceStart = static_cast<size_t>(it->second) * out.rowSize;
                    const size_t start = out.records.size();
                    out.records.resize(start + out.rowSize);
                    std::memcpy(out.records.data() + start, out.records.data() + sourceStart, out.rowSize);
                    out.ids.push_back(static_cast<int32_t>(newId));
                }
            }
        }
    }

    bool Decode(const uint8_t* data, uint32_t size, Decoded& out, const uint32_t* stringColumns,
                uint32_t stringColumnCount)
    {
        out = Decoded{};
        Parsed parsed;
        if (!Parse(data, size, parsed)) return false;

        for (const Section& sec : parsed.sections)
            if (!sec.relationship.empty()) out.hasRelationship = true;

        std::vector<FieldMeta> fields;
        const Layout layout = BuildLayout(parsed, out.hasRelationship, fields);
        out.rowSize = layout.rowSize;
        JoinStrings(data, parsed, out);

        const bool rebaseStrings =
            stringColumns && stringColumnCount && (parsed.version >= 2 || parsed.sections.size() > 1);
        std::unordered_map<int32_t, uint32_t> rowById;
        for (const Section& sec : parsed.sections)
        {
            const bool offsetMap = !sec.offsetMap.empty();
            for (uint32_t i = 0; i < sec.recordCount; ++i)
            {
                const uint8_t* record = offsetMap ? data + sec.offsetMap[i].first
                                                  : sec.records + static_cast<size_t>(i) * parsed.recordSize;
                const int32_t id = RecordId(parsed, fields, sec, record, i);

                const size_t start = out.records.size();
                out.records.resize(start + out.rowSize);
                char* decoded = out.records.data() + start;
                WriteValue(decoded + layout.idOffset, sizeof(uint32_t), static_cast<uint32_t>(id));
                for (const FieldMeta& field : fields) DecodeField(field, parsed, record, id, decoded);

                if (out.hasRelationship)
                {
                    const auto it = sec.relationship.find(i);
                    WriteValue(decoded + layout.relOffset, sizeof(uint32_t), it != sec.relationship.end() ? it->second : 0u);
                }
                if (rebaseStrings && !offsetMap)
                    RebaseStrings(parsed, fields, sec, i, stringColumns, stringColumnCount, decoded);

                rowById[id] = static_cast<uint32_t>(out.ids.size());
                out.ids.push_back(id);
            }
        }

        AppendCopies(parsed, rowById, out);
        return !out.ids.empty();
    }
}
