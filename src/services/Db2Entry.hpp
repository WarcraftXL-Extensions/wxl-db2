// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.db2 function table, apart from its publication: the tests call it directly.

#pragma once

#include "api/Db2Api.h"

namespace wxl_db2
{
    /// The table wxl.db2 publishes.
    const WXL_Db2Api& Db2Entry();
}
