// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads replaced by the native ones under the extension's settings (low_level).

#pragma once

#include "Db2Settings.hpp"

namespace wxl_db2
{
    void InstallNative(const Db2Settings& settings);
}
