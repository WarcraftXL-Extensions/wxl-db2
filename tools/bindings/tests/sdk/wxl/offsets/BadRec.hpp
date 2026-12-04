// SPDX-License-Identifier: GPL-3.0-or-later
// A made-up record with a member no binding can fill, for tools/bindings/tests/test.lua.
#pragma once

#include <cstddef>

namespace wxl::offsets::BadRec::fields
{
    inline constexpr size_t kSize = 0x8;
    inline constexpr size_t m_id = 0x0; // i32
    inline constexpr size_t m_alpha = 0x4; // u8
}
