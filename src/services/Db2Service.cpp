// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.db2: publishes the catalogue's tables (Db2Entry.cpp) for other extensions.

#include "Services.hpp"

#include "Db2Entry.hpp"

#include "api/Services.hpp"

using namespace wxl;

namespace wxl_db2
{
    void PublishDb2() { Publish<WXL_Db2Api>(&Db2Entry()); }
}
