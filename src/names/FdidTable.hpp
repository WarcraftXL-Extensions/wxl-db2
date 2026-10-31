// SPDX-License-Identifier: GPL-3.0-or-later
// The "wxl.fdid" table over the content packs' names: what the extension publishes, and what a harness hands its code.

#pragma once

#include "api/FdidApi.h"

namespace wxl_db2::names
{
    /// The version 3 table; it outlives every caller.
    const WXL_FdidApi* FdidTable();
}
