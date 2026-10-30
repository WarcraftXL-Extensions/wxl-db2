// SPDX-License-Identifier: GPL-3.0-or-later
// FileDataID to path, from the client's TextureFilePath, ModelFilePath and TextureFileData tables.

#pragma once

#include <cstdint>

namespace wxl_db2::fdid
{
    // The tables load on the first call. Returned paths stay valid for the process.

    /// FileDataID -> backslash path, or null. Textures and models share one id space.
    const char* ResolveTexture(uint32_t fileDataId);
    const char* ResolveModel(uint32_t fileDataId);

    /// MaterialResourcesID -> the texture of the wanted usage type (else the emissive one, else the
    /// first listed), or null.
    const char* ResolveMaterialTexture(uint32_t materialResourcesId, uint32_t usageHint);

    /// Model path (either separator, any case, extension optional) -> FileDataID, or 0.
    uint32_t ResolveModelId(const char* modelPath);
}
