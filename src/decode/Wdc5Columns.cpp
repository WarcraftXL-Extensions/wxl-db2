// SPDX-License-Identifier: GPL-3.0-or-later
// WDC5 metadata blocks and the decoding of each column compression.

#include "Wdc5Columns.hpp"

#include "Fail.hpp"

#include <algorithm>

namespace wxl_db2::wdc5
{
    namespace
    {
        constexpr uint32_t kPalletEntryBytes = 4;
        constexpr uint32_t kCommonEntryBytes = 8; // id + value
        constexpr uint32_t kMaxValueBits = 32;

        bool IsPallet(Compression compression)
        {
            return compression == Compression::Pallet || compression == Compression::PalletArray;
        }

        bool ReadPallets(ByteCursor& cursor, Metadata& meta, std::string* error)
        {
            for (size_t i = 0; i < meta.columns.size(); ++i)
            {
                const ColumnMeta& column = meta.columns[i];
                if (!IsPallet(static_cast<Compression>(column.compression))) continue;
                if (column.additionalDataSize % kPalletEntryBytes != 0 ||
                    !cursor.ReadArray(meta.pallets[i], column.additionalDataSize / kPalletEntryBytes))
                    return Fail(error, "WDC5: truncated pallet data");
            }
            return true;
        }

        bool ReadCommons(ByteCursor& cursor, Metadata& meta, std::string* error)
        {
            for (size_t i = 0; i < meta.columns.size(); ++i)
            {
                const ColumnMeta& column = meta.columns[i];
                if (static_cast<Compression>(column.compression) != Compression::Common) continue;
                if (column.additionalDataSize % kCommonEntryBytes != 0)
                    return Fail(error, "WDC5: malformed common-data size");
                const size_t count = column.additionalDataSize / kCommonEntryBytes;
                for (size_t j = 0; j < count; ++j)
                {
                    uint32_t id = 0, value = 0;
                    if (!cursor.Read(id) || !cursor.Read(value)) return Fail(error, "WDC5: truncated common data");
                    meta.commons[i][id] = value;
                }
            }
            return true;
        }

        // Encrypted sections list their ids between the column data and the first section.
        bool SkipEncryptedIds(ByteCursor& cursor, const Metadata& meta, std::string* error)
        {
            for (const SectionHeader& section : meta.sections)
            {
                if (section.tactKeyLookup == 0) continue;
                uint32_t count = 0;
                // The count against the bytes left first: times 4 it can pass 32 bits.
                if (!cursor.Read(count) || count > (cursor.Size() - cursor.Position()) / sizeof(uint32_t) ||
                    !cursor.Skip(static_cast<size_t>(count) * sizeof(uint32_t)))
                    return Fail(error, "WDC5: truncated encrypted-id list");
            }
            return true;
        }

        bool ReadBits(BitReader& bits, uint32_t width, uint64_t& value)
        {
            return width <= kMaxValueBits && bits.Read(width, value);
        }

        bool DecodeScalar(BitReader& bits, uint32_t rowId, const FieldMeta& field, const ColumnMeta& column,
                          const std::vector<uint32_t>& pallet, const CommonMap& common, uint32_t elements, uint32_t& out)
        {
            uint64_t value = 0;
            switch (static_cast<Compression>(column.compression))
            {
                case Compression::None:
                {
                    int width = static_cast<int>(kMaxValueBits) - field.bits;
                    if (width <= 0) width = static_cast<int>(column.value2);
                    if (width <= 0 || !ReadBits(bits, static_cast<uint32_t>(width), value)) return false;
                    out = static_cast<uint32_t>(value);
                    return true;
                }
                case Compression::Immediate:
                {
                    // An array stored bit-packed shares its bits: the column's width is the whole array's.
                    const uint32_t width = elements > 1 ? column.value2 / elements : column.value2;
                    if (!ReadBits(bits, width, value)) return false;
                    out = static_cast<uint32_t>(value);
                    return true;
                }
                case Compression::SignedImmediate:
                {
                    const uint32_t width = elements > 1 ? column.value2 / elements : column.value2;
                    if (width == 0 || !ReadBits(bits, width, value)) return false;
                    if (width < kMaxValueBits && (value & (uint64_t{1} << (width - 1))))
                        value |= ~((uint64_t{1} << width) - 1);
                    out = static_cast<uint32_t>(value);
                    return true;
                }
                case Compression::Common:
                {
                    const auto it = common.find(rowId);
                    out = it == common.end() ? column.value1 : it->second;
                    return true;
                }
                case Compression::Pallet:
                case Compression::PalletArray:
                    if (!ReadBits(bits, column.value2, value) || value >= pallet.size()) return false;
                    out = pallet[static_cast<size_t>(value)];
                    return true;
            }
            return false;
        }
    }

    bool ReadMetadata(ByteCursor& cursor, const Header& header, Metadata& out, std::string* error)
    {
        if (!cursor.ReadArray(out.sections, header.sectionCount) ||
            !cursor.ReadArray(out.fields, header.fieldCount) ||
            !cursor.ReadArray(out.columns, header.fieldCount))
            return Fail(error, "WDC5: truncated metadata");

        out.pallets.assign(header.fieldCount, {});
        out.commons.assign(header.fieldCount, {});
        return ReadPallets(cursor, out, error) && ReadCommons(cursor, out, error) &&
               SkipEncryptedIds(cursor, out, error);
    }

    uint16_t ColumnElements(const ColumnMeta& column, uint16_t declared)
    {
        if (static_cast<Compression>(column.compression) == Compression::PalletArray)
            return static_cast<uint16_t>(column.value3);
        return std::max<uint16_t>(1, declared);
    }

    bool DecodeField(BitReader& bits, uint32_t rowId, const Metadata& meta, size_t field, uint16_t elements,
                     uint32_t* values, std::string* error)
    {
        const ColumnMeta& column = meta.columns[field];
        const std::vector<uint32_t>& pallet = meta.pallets[field];
        if (static_cast<Compression>(column.compression) != Compression::PalletArray)
        {
            for (uint16_t element = 0; element < elements; ++element)
                if (!DecodeScalar(bits, rowId, meta.fields[field], column, pallet, meta.commons[field], elements, values[element]))
                    return Fail(error, "WDC5: failed to decode field " + std::to_string(field) + " (compression " + std::to_string(column.compression) + ", " + std::to_string(column.value2) + " bits)");
            return true;
        }

        // One packed index selects a run of `elements` consecutive pallet values.
        uint64_t palletIndex = 0;
        if (!ReadBits(bits, column.value2, palletIndex)) return Fail(error, "WDC5: invalid pallet-array index");
        const uint64_t first = palletIndex * elements; // 64 bits: an index of 32 bits times the elements passes 32
        if (first > pallet.size() || elements > pallet.size() - first)
            return Fail(error, "WDC5: pallet-array index is outside its pallet");
        std::copy_n(pallet.begin() + static_cast<size_t>(first), elements, values);
        return true;
    }
}
