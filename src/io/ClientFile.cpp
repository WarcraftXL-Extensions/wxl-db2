// SPDX-License-Identifier: GPL-3.0-or-later
// Whole-file reads from disk and from the client's archives.

#include "ClientFile.hpp"

#include "wxl/game/Io.hpp"

#include <fstream>
#include <iterator>

using namespace wxl;

namespace wxl_db2
{
    bool ReadLooseFile(const std::string& path, std::vector<uint8_t>& bytes)
    {
        bytes.clear();
        std::ifstream stream(path, std::ios::binary);
        if (!stream) return false;
        bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        return !bytes.empty();
    }

    bool ReadArchiveFile(const std::string& path, std::vector<uint8_t>& bytes)
    {
        namespace io = game::io;
        bytes.clear();
        void* handle = nullptr;
        if (!io::FileOpen(path.c_str(), io::kOpenWholeFile, &handle) || !handle) return false;

        uint32_t high = 0;
        const uint32_t size = io::FileSize(handle, &high);
        if (!size || high)
        {
            io::FileClose(handle);
            return false;
        }
        bytes.resize(size);
        uint32_t got = 0;
        const bool ok = io::FileRead(handle, bytes.data(), size, &got) != 0 && got == size;
        io::FileClose(handle);
        if (!ok) bytes.clear();
        return ok;
    }
}
