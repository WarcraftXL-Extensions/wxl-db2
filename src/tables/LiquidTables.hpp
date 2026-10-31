// SPDX-License-Identifier: GPL-3.0-or-later
// The client's liquid tables (LiquidType, LiquidMaterial) filled from retail DB2 files when the archives hold them.

#pragma once

#include "tables/NativeTable.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// Fills the client's table object `db` (a WowClientDB<LiquidTypeRec>) from DBFilesClient\LiquidType.db2;
    /// false when the archives hold none or it does not decode (nothing written: the client's own load runs).
    bool LoadLiquidType(void* db, const char* file, int32_t line);
    bool LoadLiquidMaterial(void* db, const char* file, int32_t line);

    /// The whole replaced load of each table: the DB2 above, else the client's .dbc as the client reads it.
    void LoadLiquidTypeTable(void* db, const char* file, int32_t line);
    void LoadLiquidMaterialTable(void* db, const char* file, int32_t line);

    /// On a stock image (no static constructor ran): gives wxl::offsets::g_liquidTypeDB and g_liquidMaterialDB
    /// a table of virtuals whose LoadRecords is Wow.exe's, then loads both through the replaced loads.
    void LoadStockImageLiquidTables(const char* file = "LiquidTables", int32_t line = 0);

    /// The last load of each table.
    const Report& LiquidTypeReport();
    const Report& LiquidMaterialReport();
}
