// SPDX-License-Identifier: GPL-3.0-or-later
// Names by FileDataID for the whole process: the content packs' listfiles, the current map's pack looked in first.

#pragma once

#include <cstdint>

namespace wxl_db2::names
{
    /// The path of an id ('\' separators, the listfile's spelling), valid for the session; null when no pack
    /// names it. Packs are found on the first lookup after a map loads: the map's own listfile, then (once a
    /// session) the data's root one; the current map's pack is looked in first, then the root's, then the others'.
    const char* Name(uint32_t id);

    /// The path into `out` (`size` bytes) and true, else the fallback "fdid\<id>.<extension>" and false.
    bool NameOr(uint32_t id, const char* extension, char* out, uint32_t size);

    /// The FileDataID of a model or map object path (either separator, any case, extension optional), or 0.
    /// Its index is built on the first call, from the packs' model names, and again when a pack is added.
    uint32_t ModelId(const char* path);

    /// How many packs are kept.
    uint32_t Packs();
}
