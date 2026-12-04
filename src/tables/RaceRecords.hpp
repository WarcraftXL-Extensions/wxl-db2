// SPDX-License-Identifier: GPL-3.0-or-later
// The client's ChrRaces record (3.3.5a): the SDK's typed view (wxl/offsets/ChrRacesRec.hpp), 0x54 bytes read by
// ChrRacesRec::Read, Wow.exe 0x008AC3D0, from 69 file columns (each localized name the client's language alone). The SDK
// asserts the size and offsets; the view types every pointer member void*, TextOf and FieldOf (TableTexts.hpp) read and
// write the text ones.

#pragma once

#include "tables/DisplayRecords.hpp"

#include "wxl/offsets/ChrRacesRec.hpp"

namespace wxl_db2::client
{
    using wxl::offsets::layout::ChrRacesRec;
}
