// SPDX-License-Identifier: GPL-3.0-or-later
// One real sparse WDC5 table (e.g. Spell.db2 of 12.1.7) decoded as the services decode it: every row written out, sorted
// by id (id, parent id, then each field's elements: an integer as its unsigned value, a string escaped), to compare with
// an independent reader; and what it costs: the decode time (best of several), the heap the table holds, the process's
// peak private bytes during the first load.
// Usage: wxl-db2-sparse-corpus <file.db2> <shapes> [<rows.tsv>] [<loads>]
// <shapes>: - (the file's, no string), or each physical field in order, comma-separated: its elements, after an s for
// strings (Spell.db2 of 12.1.7: s1,s1,s1).

#include "decode/Wdc5Table.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    namespace wdc5 = wxl_db2::wdc5;

    size_t PrivateBytes(bool peak)
    {
        PROCESS_MEMORY_COUNTERS_EX counters{};
        counters.cb = sizeof counters;
        if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof counters))
            return 0;
        return peak ? counters.PeakPagefileUsage : counters.PrivateUsage;
    }

    void Escape(std::string& out, const char* text)
    {
        for (const char* p = text; *p; ++p)
        {
            switch (*p)
            {
                case '\\': out += "\\\\"; break;
                case '\t': out += "\\t"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                default: out += *p;
            }
        }
    }

    double Mib(size_t bytes) { return bytes / (1024.0 * 1024.0); }
}

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf("usage: %s <file.db2> <shapes|-> [<rows.tsv>] [<loads>]\n", argv[0]);
        return 77;
    }
    const auto readStart = std::chrono::steady_clock::now();
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const double readMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - readStart).count();
    if (bytes.empty())
    {
        std::printf("skipped: cannot read %s\n", argv[1]);
        return 77;
    }

    std::vector<wdc5::FieldShape> shapes;
    std::string error;
    if (!wdc5::Table::DiscoverShapes(bytes.data(), bytes.size(), shapes, &error))
    {
        std::printf("FAIL shapes: %s\n", error.c_str());
        return 1;
    }
    const std::string spec = argv[2];
    if (spec != "-")
    {
        std::vector<wdc5::FieldShape> given;
        for (size_t at = 0; at <= spec.size();)
        {
            const size_t comma = std::min(spec.find(',', at), spec.size());
            std::string token = spec.substr(at, comma - at);
            wdc5::FieldShape shape;
            if (!token.empty() && token[0] == 's') shape.string = true, token.erase(0, 1);
            shape.elements = static_cast<uint16_t>(std::max(1ul, std::strtoul(token.c_str(), nullptr, 10)));
            given.push_back(shape);
            at = comma + 1;
        }
        if (given.size() != shapes.size())
        {
            std::printf("FAIL shapes: %zu given, the file has %zu fields\n", given.size(), shapes.size());
            return 1;
        }
        shapes = given;
    }
    const int loads = argc > 4 ? std::max(1, std::atoi(argv[4])) : 5;

    const size_t before = PrivateBytes(false);
    double best = 1e30, first = 0;
    wdc5::Table* table = nullptr;
    size_t peak = 0;
    for (int i = 0; i < loads; ++i)
    {
        auto* t = new wdc5::Table;
        const auto start = std::chrono::steady_clock::now();
        const bool ok = t->Load(bytes.data(), bytes.size(), shapes, 0, &error);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        if (!ok)
        {
            std::printf("FAIL load: %s\n", error.c_str());
            return 1;
        }
        if (i == 0) first = ms, peak = PrivateBytes(true), table = t;
        else delete t;
        best = std::min(best, ms);
    }

    const wdc5::Footprint f = table->Measure();
    std::printf("file          %s: %zu bytes, read in %.1f ms\n", argv[1], bytes.size(), readMs);
    std::printf("rows          %zu (%zu records, %zu copies), %u section(s) under a key left out\n", f.rows, f.records,
                f.rows - f.records, table->SkippedSections());
    std::printf("decode        first %.1f ms, best of %d %.1f ms\n", first, loads, best);
    std::printf("held          %.2f MiB: rows %.2f, values %.2f (stride %u), strings %.2f, index %.2f (%s), layout %.3f\n",
                Mib(f.Total()), Mib(f.rowBytes), Mib(f.valueBytes), f.stride, Mib(f.stringBytes), Mib(f.indexBytes),
                f.denseIndex ? "dense" : "sorted", Mib(f.metaBytes));
    std::printf("peak private %.2f MiB above the start (the file's %.2f MiB buffer included)\n",
                Mib(peak > before ? peak - before : 0) + Mib(bytes.size()), Mib(bytes.size()));

    if (argc > 3 && argv[3][0] && std::string(argv[3]) != "-")
    {
        std::vector<const wdc5::Row*> rows;
        rows.reserve(table->Rows().size());
        for (const wdc5::Row& r : table->Rows()) rows.push_back(&r);
        std::stable_sort(rows.begin(), rows.end(), [](const wdc5::Row* a, const wdc5::Row* b) { return a->id < b->id; });
        std::ofstream out(argv[3], std::ios::binary);
        std::string line;
        for (const wdc5::Row* r : rows)
        {
            line = std::to_string(r->id) + '\t' + std::to_string(r->parentId);
            for (size_t field = 0; field < shapes.size(); ++field)
                for (size_t e = 0; e < table->ElementCount(field); ++e)
                {
                    line += '\t';
                    if (shapes[field].string)
                    {
                        const char* s = table->String(*r, field, e);
                        if (s) Escape(line, s);
                        else line += "<null>";
                    }
                    else line += std::to_string(table->Value(*r, field, e));
                }
            line += '\n';
            out.write(line.data(), static_cast<std::streamsize>(line.size()));
        }
        std::printf("dump          %zu rows to %s\n", rows.size(), argv[3]);
    }
    delete table;
    return 0;
}
