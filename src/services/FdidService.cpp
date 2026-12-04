// SPDX-License-Identifier: GPL-3.0-or-later
// wxl.fdid: FileDataID and material id to the canonical path the client opens.

#include "Services.hpp"

#include "names/FdidTable.hpp"

#include <wxl/Fdid.hpp>

using namespace wxl;

namespace wxl_db2
{
    void PublishFdid() { Publish<wxl::Fdid>(names::FdidTable()); }
}
