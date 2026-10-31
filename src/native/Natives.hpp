// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads replaced whole: the liquid tables from a retail DB2, else as the client loads them.

#pragma once

#include "gen/Types.gen.hpp"

namespace wxl_db2::native
{
    void __fastcall WowClientDB_Common_LiquidTypeRec_Load(gen::WowClientDB_Common_LiquidTypeRec* self, void* edx,
                                                          const char* file, int32_t line);
    void __fastcall WowClientDB_Common_LiquidMaterialRec_Load(gen::WowClientDB_Common_LiquidMaterialRec* self, void* edx,
                                                              const char* file, int32_t line);
}
