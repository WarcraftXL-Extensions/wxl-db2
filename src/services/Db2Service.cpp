// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.db2: publishes the catalogue's tables (Db2Entry.cpp) for other extensions.

#include "Services.hpp"

#include "Db2Entry.hpp"

#include <wxl/Db2.hpp>

using namespace wxl;

namespace wxl_db2
{
    void PublishDb2() { Publish<wxl::Db2>(&Db2Entry()); }
}
