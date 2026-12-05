// SPDX-License-Identifier: GPL-3.0-or-later
// The client's table loads wrapped under the extension's settings (low_level): the client's own load, the retail rows
// around it.

#pragma once

#include "Db2Settings.hpp"

namespace wxl_db2
{
    void InstallNative(const Db2Settings& settings);
}
