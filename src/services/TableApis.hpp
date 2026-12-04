// SPDX-License-Identifier: GPL-3.0-or-later
// The function tables of every catalogue table, by table id.

#pragma once

#include <cstdint>

namespace wxl_db2
{
    /// The function table (WXL_Db2<Table>Api) of the catalogue table `id`, null for an unknown id or a `version` above the
    /// table's. The table is the same at each call.
    const void* FindTableApi(uint32_t id, uint32_t version);
}
