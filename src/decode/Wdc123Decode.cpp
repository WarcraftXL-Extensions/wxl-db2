// SPDX-License-Identifier: GPL-3.0-or-later
// WDC1/2/3 decoding: joins the string tables, decodes every record, then appends the copies.

#include "Wdc123Decode.hpp"

#include "Wdc123Fields.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace wxl_db2::wdc123
{
    namespace
    {
        constexpr uint32_t kFirstStringTable = 1; // offset 0 of the joined table is an empty string

        /// WDC2+ string offsets count from the field's position in one blob: every section's records,
        /// then every section's string table.
        struct StringBlob
        {
            uint32_t recordBytes = 0;   // the records of every section
            uint32_t recordsBefore = 0; // records of the sections before the current one
        };

        uint32_t RecordBytes(const Parsed& parsed)
        {
            uint32_t records = 0;
            for (const Section& sec : parsed.sections)
                if (sec.offsetMap.empty()) records += sec.recordCount;
            return records * parsed.recordSize;
        }

        /// Joins every section's string table after an empty string, so a field without one reads "".
        void JoinStrings(const uint8_t* data, Parsed& parsed, Decoded& out)
        {
            out.strings.assign(kFirstStringTable, '\0');
            for (Section& sec : parsed.sections)
            {
                sec.stringBaseInBlob = static_cast<uint32_t>(out.strings.size());
                if (!sec.stringSize) continue;
                const char* table = reinterpret_cast<const char*>(data + sec.stringFileOffset);
                out.strings.insert(out.strings.end(), table, table + sec.stringSize);
            }
        }

        /// Marks the fields the caller's row reads as strings; the id slot never is one.
        bool MarkStrings(std::vector<FieldMeta>& fields, std::span<const uint32_t> stringSlots)
        {
            bool any = false;
            for (FieldMeta& field : fields)
            {
                const bool listed = std::ranges::find(stringSlots, field.outByteOffset) != stringSlots.end();
                field.isString = listed && !field.isInlineId;
                any = any || field.isString;
            }
            return any;
        }

        /// Rebases the string offsets of one decoded record onto the joined string table.
        void RebaseStrings(const Parsed& parsed, const std::vector<FieldMeta>& fields, const Section& sec,
                           const StringBlob& blob, uint32_t recordIndex, char* decoded)
        {
            for (const FieldMeta& field : fields)
            {
                if (!field.isString) continue;
                char* dst = decoded + field.outByteOffset;
                uint32_t raw;
                std::memcpy(&raw, dst, sizeof(raw));
                if (raw == 0) continue;

                uint32_t rebased = raw + sec.stringBaseInBlob; // WDC1: from the section's string table
                if (parsed.version >= 2)
                {
                    const uint32_t fieldInBlob =
                        (blob.recordsBefore + recordIndex) * parsed.recordSize + field.fieldOffsetBits / 8;
                    rebased = raw + fieldInBlob - blob.recordBytes + kFirstStringTable;
                }
                std::memcpy(dst, &rebased, sizeof(rebased));
            }
        }

        /// An offset-map record holds its strings inline, so every field after one moves: walks the
        /// record in field order and copies each string to the end of `strings`.
        bool DecodeInlineRecord(const Parsed& parsed, const std::vector<FieldMeta>& fields, const uint8_t* record,
                                uint32_t size, int32_t id, char* decoded, std::vector<char>& strings)
        {
            uint32_t at = 0;
            for (const FieldMeta& field : fields)
            {
                if (field.isString)
                {
                    const auto* end = static_cast<const uint8_t*>(std::memchr(record + at, 0, size - at));
                    if (!end) return false;
                    WriteValue(decoded + field.outByteOffset, sizeof(uint32_t), strings.size());
                    strings.insert(strings.end(), record + at, end + 1);
                    at = static_cast<uint32_t>(end + 1 - record);
                    continue;
                }
                if (field.storageType == StorageType::CommonData)
                {
                    DecodeField(field, parsed, record, id, decoded); // stored outside the record
                    continue;
                }
                const uint32_t bytes = UncompressedBytes(field);
                if (field.storageType != StorageType::None || bytes > size - at) return false;
                if (!field.isInlineId) DecodeUncompressed(field, record + at, decoded);
                at += bytes;
            }
            return true;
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

    bool Decode(const uint8_t* data, uint32_t size, Decoded& out, std::span<const uint32_t> stringSlots)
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

        const bool hasStrings = MarkStrings(fields, stringSlots);
        StringBlob blob{RecordBytes(parsed)};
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
                if (offsetMap && hasStrings)
                {
                    if (!DecodeInlineRecord(parsed, fields, record, sec.offsetMap[i].second, id, decoded, out.strings))
                        return false;
                }
                else
                {
                    for (const FieldMeta& field : fields) DecodeField(field, parsed, record, id, decoded);
                }

                if (out.hasRelationship)
                {
                    const auto it = sec.relationship.find(i);
                    WriteValue(decoded + layout.relOffset, sizeof(uint32_t), it != sec.relationship.end() ? it->second : 0u);
                }
                if (hasStrings && !offsetMap) RebaseStrings(parsed, fields, sec, blob, i, decoded);

                rowById[id] = static_cast<uint32_t>(out.ids.size());
                out.ids.push_back(id);
            }
            if (!offsetMap) blob.recordsBefore += sec.recordCount;
        }

        AppendCopies(parsed, rowById, out);
        return !out.ids.empty();
    }
}
