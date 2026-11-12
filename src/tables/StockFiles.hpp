// SPDX-License-Identifier: GPL-3.0-or-later
// For tests on the stock image: the client's file layer answered from memory and folders, its allocator counted.

#pragma once

#include "StockImage.hpp"

#include "wxl/offsets/SFile.hpp"
#include "wxl/offsets/free/S.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace wxl_db2::stockfiles
{
    struct Open
    {
        std::vector<uint8_t> bytes;
        size_t at = 0;
    };

    /// Name (as the client asks, lower case, '\') -> bytes; then each folder, by the name's lower-case path.
    inline std::map<std::string, std::vector<uint8_t>> g_files;
    inline std::vector<std::string> g_folders;
    inline size_t g_live = 0, g_peak = 0, g_allocs = 0;
    /// Allocations the allocator could not give. The client's own reports one and exits (SMemAlloc 0x0076E540,
    /// SMem_ReportAllocationFailure 0x0076E4E0): a test of a damaged file expects none.
    inline size_t g_refused = 0;
    inline std::map<void*, size_t> g_blocks;

    inline std::string Key(const char* name)
    {
        std::string k(name ? name : "");
        for (char& c : k)
            c = c == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return k;
    }

    /// `rel` (lower case, '/') under `dir` as the disk spells it, each part matched without case; "" when absent.
    inline std::string Spelled(const std::string& dir, const std::string& rel)
    {
        namespace fs = std::filesystem;
        fs::path at = dir;
        std::error_code ec;
        for (size_t from = 0; from <= rel.size();)
        {
            const size_t slash = std::min(rel.find('/', from), rel.size());
            const std::string part = rel.substr(from, slash - from);
            bool found = false;
            for (const auto& entry : fs::directory_iterator(at, ec))
                if (Key(entry.path().filename().string().c_str()) == part)
                {
                    at = entry.path(), found = true;
                    break;
                }
            if (!found || ec)
                return {};
            from = slash + 1;
        }
        return at.string();
    }

    inline bool Find(const char* name, std::vector<uint8_t>& out)
    {
        const std::string key = Key(name);
        if (const auto it = g_files.find(key); it != g_files.end())
            return out = it->second, true;
        std::string rel = key;
        std::replace(rel.begin(), rel.end(), '\\', '/');
        for (const std::string& dir : g_folders)
        {
            std::ifstream in(dir + "/" + rel, std::ios::binary);
            if (!in)
                in.open(Spelled(dir, rel), std::ios::binary);
            if (in)
                return out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()), true;
        }
        return false;
    }

    inline int32_t __stdcall OpenEx(void*, const char* name, uint32_t, void** result)
    {
        auto* f = new Open;
        if (!Find(name, f->bytes))
            return delete f, *result = nullptr, 0;
        *result = f;
        return 1;
    }

    inline uint32_t __stdcall GetFileSize(void* file, uint32_t* high)
    {
        if (high)
            *high = 0;
        return static_cast<uint32_t>(static_cast<Open*>(file)->bytes.size());
    }

    inline int32_t __stdcall ReadFile(void* file, void* buffer, uint32_t count, uint32_t* read, void*, uint32_t)
    {
        auto* f = static_cast<Open*>(file);
        const size_t n = std::min<size_t>(count, f->bytes.size() - f->at);
        std::memcpy(buffer, f->bytes.data() + f->at, n);
        f->at += n;
        if (read)
            *read = static_cast<uint32_t>(n);
        return n == count;
    }

    inline int32_t __stdcall CloseFile(void* file)
    {
        delete static_cast<Open*>(file);
        return 1;
    }

    inline void* __stdcall Alloc(size_t bytes, const char*, int32_t, uint32_t)
    {
        void* p = std::malloc(bytes ? bytes : 1);
        if (!p)
        {
            ++g_refused;
            return nullptr;
        }
        std::memset(p, 0xCD, bytes);   // what an allocator leaves: never zero by chance
        g_blocks[p] = bytes;
        g_live += bytes, ++g_allocs;
        g_peak = std::max(g_peak, g_live);
        return p;
    }

    inline int32_t __stdcall Free(void* p, const char*, int32_t, uint32_t)
    {
        if (!p)
            return 0;
        g_live -= g_blocks[p];
        g_blocks.erase(p);
        std::free(p);
        return 1;
    }

    /// Sends the client's file reads and its allocator here.
    inline void Install()
    {
        namespace off = wxl::offsets;
        wxl::stock::Stub(off::SFile::OpenEx, reinterpret_cast<const void*>(&OpenEx));
        wxl::stock::Stub(off::SFileGetFileSize, reinterpret_cast<const void*>(&GetFileSize));
        wxl::stock::Stub(off::SFileReadFile, reinterpret_cast<const void*>(&ReadFile));
        wxl::stock::Stub(off::SFileCloseFile, reinterpret_cast<const void*>(&CloseFile));
        wxl::stock::Stub(off::SMemAlloc, reinterpret_cast<const void*>(&Alloc));
        wxl::stock::Stub(off::SMemFree, reinterpret_cast<const void*>(&Free));
    }

    /// Restarts the peak count from what is live now.
    inline void ResetPeak() { g_peak = g_live; }
}
