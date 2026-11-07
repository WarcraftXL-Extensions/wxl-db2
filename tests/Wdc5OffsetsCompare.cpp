// SPDX-License-Identifier: GPL-3.0-or-later
// Every WDC5 table of some folders decoded twice: each field after the one before (the decoder before 2026-11-07) and
// each field from its own bit offset (now). A table both read must give the same rows, ids, parents, values and
// strings, field by field; every difference is listed with the file's layout around it (the field's declared offset
// against where the field before ends), and the tables only one of them reads are counted apart.
//
//   wxl-db2-wdc5-offsets [<folders separated by '|'>]   (default: $WXL_DB2_COMPARE_DIRS; skipped without)

#include "decode/ByteCursor.hpp"
#include "decode/Wdc5Columns.hpp"
#include "decode/Wdc5Format.hpp"
#include "decode/Wdc5Table.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace wdc5 = wxl_db2::wdc5;

namespace
{
    std::vector<uint8_t> Read(const fs::path& p)
    {
        std::ifstream f(p, std::ios::binary);
        return f ? std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {}) : std::vector<uint8_t>{};
    }

    /// The fields whose declared bit offset is not where the field before ends (its bits as the old decoder read
    /// them: none of a Common field), each as "field N at bit B, after bit E".
    std::string Gaps(const std::vector<uint8_t>& bytes, const std::vector<wdc5::FieldShape>& shapes)
    {
        wxl_db2::ByteCursor cursor(bytes.data(), bytes.size());
        wdc5::Header header{};
        wdc5::Metadata meta;
        if (!cursor.Read(header) || !wdc5::ReadMetadata(cursor, header, meta, nullptr))
            return "metadata unreadable";
        std::string out;
        uint32_t at = 0;
        for (size_t f = 0; f < header.fieldCount; ++f)
        {
            const wdc5::ColumnMeta& c = meta.columns[f];
            const auto kind = static_cast<wdc5::Compression>(c.compression);
            if (kind != wdc5::Compression::Common && c.recordOffsetBits != at)
                out += (out.empty() ? "" : "; ") + std::string("field ") + std::to_string(f) + " at bit " +
                       std::to_string(c.recordOffsetBits) + ", the old read at bit " + std::to_string(at);
            const uint16_t elements = wdc5::ColumnElements(c, shapes[f].elements);
            uint32_t used = 0;
            switch (kind)
            {
            case wdc5::Compression::None:
            {
                int width = 32 - meta.fields[f].bits;
                if (width <= 0) width = static_cast<int>(c.value2);
                used = static_cast<uint32_t>(width) * elements;
                break;
            }
            case wdc5::Compression::Immediate:
            case wdc5::Compression::SignedImmediate: used = (elements > 1 ? c.value2 / elements : c.value2) * elements; break;
            case wdc5::Compression::Common: used = 0; break;
            case wdc5::Compression::Pallet: used = c.value2 * elements; break;
            case wdc5::Compression::PalletArray: used = c.value2; break;
            }
            at += used;
        }
        return out;
    }

    /// The bit-packed arrays a file does not size by itself (one packed width for the whole array), as the
    /// extension's definitions declare them (src/schemas/light/LightTables.cpp: LightParamsID[8]).
    struct Override
    {
        const char* file;
        size_t field;
        uint16_t elements;
    };
    constexpr Override kOverrides[] = {{"light.db2", 4, 8}};

    struct Totals
    {
        int files = 0, wdc5 = 0, other = 0, bothRead = 0, same = 0, oldOnly = 0, newOnly = 0, neither = 0;
    };
}

int main(int argc, char** argv)
{
    const char* arg = argc > 1 ? argv[1] : std::getenv("WXL_DB2_COMPARE_DIRS");
    if (!arg || !*arg)
    {
        std::printf("no folders (WXL_DB2_COMPARE_DIRS): skipped\n");
        return 77;
    }
    std::vector<fs::path> files;
    for (std::string all = arg; !all.empty();)
    {
        const size_t bar = all.find('|');
        const fs::path root = all.substr(0, bar);
        all = bar == std::string::npos ? std::string() : all.substr(bar + 1);
        std::error_code ec;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec))
        {
            if (ec || !it->is_regular_file(ec))
                continue;
            std::string ext = it->path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (ext == ".db2")
                files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());

    Totals t;
    for (const fs::path& path : files)
    {
        ++t.files;
        const std::vector<uint8_t> bytes = Read(path);
        uint32_t magic = 0;
        if (bytes.size() >= 4)
            std::memcpy(&magic, bytes.data(), 4);
        const std::string name = path.filename().string();
        if (magic != wdc5::kMagic)
        {
            ++t.other;
            std::printf("other  %-36s %.4s: another decoder, not changed\n", name.c_str(), bytes.size() >= 4 ? reinterpret_cast<const char*>(bytes.data()) : "????");
            continue;
        }
        ++t.wdc5;
        std::vector<wdc5::FieldShape> shapes;
        std::string why;
        if (!wdc5::Table::DiscoverShapes(bytes.data(), bytes.size(), shapes, &why))
        {
            ++t.neither;
            std::printf("FAIL   %-36s shapes: %s\n", name.c_str(), why.c_str());
            continue;
        }
        for (const Override& o : kOverrides)
            if (_stricmp(name.c_str(), o.file) == 0 && o.field < shapes.size())
                shapes[o.field].elements = o.elements;
        wdc5::Table before, now;
        std::string whyBefore, whyNow;
        wdc5::ReadFieldsAtTheirOffsets(false);
        const bool readBefore = before.Load(bytes.data(), bytes.size(), shapes, 0, &whyBefore);
        wdc5::ReadFieldsAtTheirOffsets(true);
        const bool readNow = now.Load(bytes.data(), bytes.size(), shapes, 0, &whyNow);
        const std::string gaps = Gaps(bytes, shapes);

        if (!readBefore || !readNow)
        {
            if (readNow)
                ++t.newOnly;
            else if (readBefore)
                ++t.oldOnly;
            else
                ++t.neither;
            std::printf("%-6s %-36s before: %s; now: %s%s%s\n", readNow ? "NEW" : readBefore ? "LOST" : "NONE", name.c_str(),
                        readBefore ? "read" : whyBefore.c_str(), readNow ? "read" : whyNow.c_str(), gaps.empty() ? "" : "; layout: ",
                        gaps.c_str());
            continue;
        }
        ++t.bothRead;

        // Field by field, every row: ids, parents, every element of every field, and the strings.
        size_t fields = shapes.size(), differ = 0;
        std::string first;
        bool same = before.Rows().size() == now.Rows().size();
        for (size_t r = 0; same && r < now.Rows().size(); ++r)
        {
            const wdc5::Row& a = before.Rows()[r];
            const wdc5::Row& b = now.Rows()[r];
            if (a.id != b.id || a.parentId != b.parentId)
            {
                ++differ;
                if (first.empty())
                    first = "row " + std::to_string(r) + " id " + std::to_string(a.id) + " -> " + std::to_string(b.id);
                continue;
            }
            for (size_t f = 0; f < fields; ++f)
                for (size_t e = 0; e < now.ElementCount(f); ++e)
                {
                    const uint32_t va = before.Value(a, f, e), vb = now.Value(b, f, e);
                    const char* sa = before.String(a, f, e);
                    const char* sb = now.String(b, f, e);
                    const bool stringsSame = (!sa && !sb) || (sa && sb && std::strcmp(sa, sb) == 0);
                    if (va != vb || !stringsSame)
                    {
                        ++differ;
                        if (first.empty())
                            first = "id " + std::to_string(b.id) + " field " + std::to_string(f) + "[" + std::to_string(e) + "] " +
                                    std::to_string(va) + " -> " + std::to_string(vb);
                    }
                }
        }
        if (!same)
            first = "rows " + std::to_string(before.Rows().size()) + " -> " + std::to_string(now.Rows().size());
        const bool equal = same && !differ;
        t.same += equal;
        std::printf("%-6s %-36s %zu rows, %zu fields%s%s%s%s\n", equal ? "same" : "DIFF", name.c_str(), now.Rows().size(), fields,
                    equal ? "" : ", ", equal ? "" : (std::to_string(differ) + " values differ, first " + first).c_str(),
                    gaps.empty() ? "" : "; layout: ", gaps.c_str());
    }
    std::printf("%d files: %d WDC5 (%d read by both, %d the same field by field; %d read only now, %d only before, %d by "
                "neither), %d of another format\n",
                t.files, t.wdc5, t.bothRead, t.same, t.newOnly, t.oldOnly, t.neither, t.other);
    return t.same == t.bothRead && t.oldOnly == 0 ? 0 : 1;
}
