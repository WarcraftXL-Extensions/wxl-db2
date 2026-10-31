// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.fdid" service in C++: `Service<Fdid> fdid;`, then fdid->Texture(id). A consumer keeps a copy of it.

#pragma once

#include "FdidApi.h"

#include <wxl/Service.hpp>

/// FileDataIDs and material ids resolved to client paths; a path stays valid for the process, null
/// when unresolved.
class Fdid
{
public:
    Fdid() = default;
    explicit Fdid(const WXL_FdidApi* api) : m_api(api) {}

    /// A FileDataID's canonical path, or null when no pack names it.
    const char* Name(uint32_t id) const { return m_api->Name(id); }
    /// The path into `out` and true, else the fallback "fdid\<id>.<extension>" and false.
    template <uint32_t N>
    bool NameOr(uint32_t id, const char* extension, char (&out)[N]) const { return m_api->NameOr(id, extension, out, N) != 0; }
    /// Version 2's names: the same as Name.
    const char* Texture(uint32_t fileDataId) const { return m_api->ResolveTexture(fileDataId); }
    const char* Model(uint32_t fileDataId) const { return m_api->ResolveModel(fileDataId); }
    /// A MaterialResourcesID's texture: the file of `usageHint` (0 base, 1 specular, 2 emissive), else the
    /// emissive one, else the first listed.
    const char* MaterialTexture(uint32_t materialResourcesId, uint32_t usageHint) const
    {
        return m_api->ResolveMaterialTexture(materialResourcesId, usageHint);
    }

private:
    const WXL_FdidApi* m_api = nullptr;
};

template <>
struct wxl::ServiceTraits<Fdid>
{
    using Table                           = WXL_FdidApi;
    static constexpr const char* kName    = "wxl.fdid";
    static constexpr uint32_t    kVersion = WXL_FDID_API_VERSION;
};
