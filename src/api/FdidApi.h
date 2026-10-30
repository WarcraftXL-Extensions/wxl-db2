// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.fdid" service: FileDataID and material id to client path.

#ifndef WXL_FDID_API_H
#define WXL_FDID_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Paths come from TextureFilePath, ModelFilePath and TextureFileData, read on the first call. A
// returned path stays valid for the process.

#define WXL_FDID_API_VERSION 2

typedef struct WXL_FdidApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Texture FileDataID (MDID/MHID) -> backslash path, or NULL when unresolved.
    const char*(__cdecl* ResolveTexture)(uint32_t fileDataId);

    /// Model FileDataID (MDDF/MODF) -> backslash path, or NULL when unresolved.
    const char*(__cdecl* ResolveModel)(uint32_t fileDataId);

    /// MaterialResourcesID -> texture path, or NULL. Picks the file of `usageHint` (TextureFileData
    /// UsageType: 0 base, 1 specular, 2 emissive), else the emissive one, else the first listed.
    const char*(__cdecl* ResolveMaterialTexture)(uint32_t materialResourcesId, uint32_t usageHint);
} WXL_FdidApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_FDID_API_H
