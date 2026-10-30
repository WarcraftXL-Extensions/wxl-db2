// SPDX-License-Identifier: GPL-3.0-or-later
// Whole-file reads: a loose file beside the client, or a file from the client's mounted archives.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wxl_db2
{
    /// A loose file on disk; false when it is absent or empty.
    bool ReadLooseFile(const std::string& path, std::vector<uint8_t>& bytes);

    /// A file through the client's archive set; false when it is absent or the read falls short.
    bool ReadArchiveFile(const std::string& path, std::vector<uint8_t>& bytes);
}
