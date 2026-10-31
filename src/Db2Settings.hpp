// SPDX-License-Identifier: GPL-3.0-or-later
// What wxl-db2 turns on (off: the client's own function). Read once at start: a change takes effect on the next launch.

#pragma once

#include <wxl/Annotate.hpp>

struct WXL_SETTINGS("Db2") Db2Settings
{
    /// The liquid tables (LiquidType, LiquidMaterial) read from retail DB2 files when the archives hold them; the
    /// client's own files otherwise.
    WXL_SETTING() bool NativeTables = true;
};
