// SPDX-License-Identifier: GPL-3.0-or-later
// FileDataID to path through the content packs' names, and a material's texture through TextureFileData.

#pragma once

#include <cstdint>

namespace wxl_db2::fdid
{
    // Returned paths stay valid for the process.

    /// FileDataID -> backslash path (names/PackNames), or null. Textures and models share one id space.
    const char* Name(uint32_t fileDataId);

    /// The path into `out` (`size` bytes) and 1, else the fallback "fdid\<id>.<extension>" and 0.
    int NameOr(uint32_t fileDataId, const char* extension, char* out, uint32_t size);

    /// MaterialResourcesID -> the texture of the wanted usage type (else the emissive one, else the
    /// first listed), or null. TextureFileData loads on the first call.
    const char* ResolveMaterialTexture(uint32_t materialResourcesId, uint32_t usageHint);

    /// Model path (either separator, any case, extension optional) -> FileDataID, or 0.
    uint32_t ResolveModelId(const char* modelPath);
}
