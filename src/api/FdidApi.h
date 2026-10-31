// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.fdid" service: FileDataID and material id to the canonical path the client opens.

#ifndef WXL_FDID_API_H
#define WXL_FDID_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Names come from the content packs' listfiles (`World\Maps\<map>\listfile.csv`, then the data's root
// `listfile.csv`), the current map's pack looked in first, then the root's, then the other maps'. A
// returned path stays valid for the process.

#define WXL_FDID_API_VERSION 3

typedef struct WXL_FdidApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Version 2's names: the same as Name.
    const char*(__cdecl* ResolveTexture)(uint32_t fileDataId);
    const char*(__cdecl* ResolveModel)(uint32_t fileDataId);

    /// MaterialResourcesID -> texture path, or NULL. Picks the file of `usageHint` (TextureFileData
    /// UsageType: 0 base, 1 specular, 2 emissive), else the emissive one, else the first listed.
    const char*(__cdecl* ResolveMaterialTexture)(uint32_t materialResourcesId, uint32_t usageHint);

    /// Version 3. A FileDataID's canonical path (backslashes, the listfile's spelling), or NULL when no
    /// pack names it.
    const char*(__cdecl* Name)(uint32_t id);

    /// 1 and the path in `out` (`size` bytes), else 0 and the fallback "fdid\<id>.<extension>".
    int(__cdecl* NameOr)(uint32_t id, const char* extension, char* out, uint32_t size);
} WXL_FdidApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_FDID_API_H
