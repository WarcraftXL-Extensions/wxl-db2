// SPDX-License-Identifier: GPL-3.0-or-later
// Whole files on disk (Win32, outside the client's archives): the extension's own folder and its caches.

#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace wxl_db2::names
{
    inline constexpr uint32_t kPathSize = 260;

    /// The folder of the module this code is linked into, without its trailing '\'; false when unknown.
    bool ModuleFolder(char (&out)[kPathSize]);

    /// Creates a folder (its parent must exist); true when it is there afterwards.
    bool MakeFolder(const char* path);

    /// A whole file read into `out`; false (and `out` emptied) when it cannot be read.
    bool ReadDiskFile(const char* path, std::vector<uint8_t>& out);

    /// A whole file written beside its name then moved over it, so a reader never sees half of it.
    bool WriteDiskFile(const char* path, std::span<const uint8_t> bytes);
}
