// SPDX-License-Identifier: GPL-3.0-or-later
// A table's texts packed in the client's block shape, and FileDataID columns' paths through the one name service.

#include "tables/TableTexts.hpp"

#include "names/PackNames.hpp"
#include "schemas/fdid/FdidResolver.hpp"

#include "wxl/game/Io.hpp"
#include "wxl/offsets/free/S.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace wxl_db2::tables
{
    namespace
    {
        void* Alloc(size_t bytes, const char* file, int32_t line)
        {
            return wxl::game::Native<wxl::offsets::SMemAllocFn>(wxl::offsets::SMemAlloc)(bytes, file, line, 0);
        }

        bool StartsWith(const char* text, const char* folder)
        {
            for (; *folder; ++text, ++folder)
            {
                const char a = *text == '/' ? '\\' : *text, b = *folder == '/' ? '\\' : *folder;
                if (!a || std::tolower(static_cast<unsigned char>(a)) != std::tolower(static_cast<unsigned char>(b)))
                    return false;
            }
            return true;
        }
    }

    const FileColumn& FileOf(const TableBinding& binding, uint16_t offset, int16_t column)
    {
        static constexpr FileColumn kWhole{0, "", ""};
        for (const FileColumn& f : binding.files)
            if (f.offset == offset && (f.column < 0 || column < 0 || f.column == column))
                return f;
        return kWhole;
    }

    bool PackStrings(uint8_t* records, uint32_t rows, const TableBinding& binding, const char* file, int32_t line,
                     ClientTable const& table, Report& report, const char* prefix, size_t prefixBytes)
    {
        std::unordered_map<std::string_view, uint32_t> at;
        // An empty text points at the client's own leading "" when its block has one.
        const size_t empty = prefixBytes && !prefix[0] ? 0 : prefixBytes;
        size_t bytes = empty == prefixBytes ? prefixBytes + 1 : prefixBytes;
        for (uint32_t r = 0; r < rows; ++r)
            for (const Bound& b : binding.bound)
                if (IsText(b.kind))
                {
                    const char* text = *reinterpret_cast<const char**>(records + size_t(r) * binding.recordSize + b.offset);
                    if (*text && at.emplace(text, uint32_t(bytes)).second)
                        bytes += std::strlen(text) + 1;
                }
        char* block = static_cast<char*>(Alloc(bytes, file, line));
        if (!block)
            return false;
        if (prefixBytes)
            std::memcpy(block, prefix, prefixBytes);
        block[empty] = 0;
        for (const auto& [text, offset] : at)
            std::memcpy(block + offset, text.data(), text.size() + 1);
        for (uint32_t r = 0; r < rows; ++r)
            for (const Bound& b : binding.bound)
                if (IsText(b.kind))
                {
                    auto& slot = *reinterpret_cast<const char**>(records + size_t(r) * binding.recordSize + b.offset);
                    slot = *slot ? block + at.find(slot)->second : block + empty;
                }
        *table.strings = block;
        report.stringBytes = bytes;
        return true;
    }

    const char* FileNameOf(const FileColumn& column, uint32_t id, std::deque<std::string>& texts, bool& named)
    {
        named = false;
        if (!id)
            return "";
        char path[260];
        if (column.material)
        {
            // A material's base texture (TextureFileData usage 0); none resolved: no name, as a row without one.
            const char* texture = fdid::ResolveMaterialTexture(id, 0);
            named = texture != nullptr;
            if (!named)
                return "";
            std::snprintf(path, sizeof path, "%s", texture);
        }
        else
            named = names::NameOr(id, column.extension, path, sizeof path);
        const char* text = path;
        if (column.baseName)
        {
            // The last part, without its extension; a fallback name means nothing in the client's folder: none.
            if (!named)
                return "";
            if (const char* slash = std::strrchr(path, '\\'))
                text = slash + 1;
            if (char* dot = std::strrchr(path + (text - path), '.'))
                *dot = 0;
        }
        else if (named && column.folder[0] && StartsWith(path, column.folder))
            text += std::strlen(column.folder);
        texts.emplace_back(text);
        return texts.back().c_str();
    }
}
