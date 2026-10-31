// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.fdid" table (names/FdidTable.hpp).

#include "names/FdidTable.hpp"

#include "schemas/fdid/FdidResolver.hpp"

namespace wxl_db2::names
{
    namespace
    {
        const WXL_FdidApi g_api = {
            sizeof(WXL_FdidApi), WXL_FDID_API_VERSION,
            &fdid::Name, &fdid::Name, &fdid::ResolveMaterialTexture, &fdid::Name, &fdid::NameOr,
        };
    }

    const WXL_FdidApi* FdidTable() { return &g_api; }
}
