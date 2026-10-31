// SPDX-License-Identifier: GPL-3.0-or-later
// Whole files on disk through Win32 (names/DiskFiles.hpp).

#include "names/DiskFiles.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace wxl_db2::names
{
    namespace
    {
        constexpr DWORD kPiece = 16u << 20;  // ReadFile/WriteFile take a DWORD: pieces keep each call small

        struct Handle
        {
            HANDLE h;
            ~Handle()
            {
                if (h != INVALID_HANDLE_VALUE)
                    CloseHandle(h);
            }
        };
    }

    bool ModuleFolder(char (&out)[kPathSize])
    {
        HMODULE module = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCSTR>(&ModuleFolder), &module))
            return false;
        const DWORD n = GetModuleFileNameA(module, out, kPathSize);
        if (n == 0 || n >= kPathSize)
            return false;
        char* slash = std::strrchr(out, '\\');
        if (!slash)
            return false;
        *slash = '\0';
        return true;
    }

    bool MakeFolder(const char* path)
    {
        if (CreateDirectoryA(path, nullptr))
            return true;
        const DWORD attributes = GetFileAttributesA(path);
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
    }

    bool ReadDiskFile(const char* path, std::vector<uint8_t>& out)
    {
        out.clear();
        const Handle file{CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        LARGE_INTEGER size{};
        if (file.h == INVALID_HANDLE_VALUE || !GetFileSizeEx(file.h, &size) || size.QuadPart > 0x7FFFFFFF)
            return false;
        out.resize(static_cast<size_t>(size.QuadPart));
        for (size_t at = 0; at < out.size();)
        {
            const DWORD want = static_cast<DWORD>(out.size() - at < kPiece ? out.size() - at : kPiece);
            DWORD got = 0;
            if (!ReadFile(file.h, out.data() + at, want, &got, nullptr) || got == 0)
                return out.clear(), false;
            at += got;
        }
        return true;
    }

    bool WriteDiskFile(const char* path, std::span<const uint8_t> bytes)
    {
        char temporary[kPathSize];
        if (std::snprintf(temporary, sizeof temporary, "%s.tmp", path) >= static_cast<int>(sizeof temporary))
            return false;
        bool written = true;
        {
            const Handle file{CreateFileA(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
            if (file.h == INVALID_HANDLE_VALUE)
                return false;
            for (size_t at = 0; at < bytes.size() && written;)
            {
                const DWORD want = static_cast<DWORD>(bytes.size() - at < kPiece ? bytes.size() - at : kPiece);
                DWORD put = 0;
                written = WriteFile(file.h, bytes.data() + at, want, &put, nullptr) && put == want;
                at += put;
            }
        }
        if (written && MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING))
            return true;
        DeleteFileA(temporary);
        return false;
    }
}
