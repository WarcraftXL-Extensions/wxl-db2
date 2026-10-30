// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.fdid: FileDataID and material id to client path.

#include "Services.hpp"

#include "api/FdidApi.h"
#include "schemas/fdid/FdidResolver.hpp"

#include "wxl/Service.hpp"

namespace wxl_db2
{
    namespace
    {
        const WXL_FdidApi g_api = {
            sizeof(WXL_FdidApi), WXL_FDID_API_VERSION,
            &fdid::ResolveTexture, &fdid::ResolveModel, &fdid::ResolveMaterialTexture,
        };
    }

    void PublishFdid() { wxl::Publish("wxl.fdid", WXL_FDID_API_VERSION, &g_api); }
}
