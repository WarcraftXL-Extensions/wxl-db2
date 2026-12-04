// SPDX-License-Identifier: GPL-3.0-or-later
// A made-up record in the SDK's offsets header format, for tools/bindings/tests/test.lua.
#pragma once

#include <cstddef>
#include <cstdint>

namespace wxl::offsets::GadgetRec
{
    inline constexpr uintptr_t Read = 0x00400000;
}

namespace wxl::offsets::GadgetRec::fields
{
    inline constexpr size_t kSize = 0x48;
    inline constexpr size_t m_id = 0x0; // i32
    inline constexpr size_t m_name = 0x4; // ptr
    inline constexpr size_t m_boxMinX = 0x8; // f32
    inline constexpr size_t m_boxMinY = 0xC; // f32
    inline constexpr size_t m_boxMinZ = 0x10; // f32
    inline constexpr size_t m_boxMaxX = 0x14; // f32
    inline constexpr size_t m_boxMaxY = 0x18; // f32
    inline constexpr size_t m_boxMaxZ = 0x1C; // f32
    inline constexpr size_t m_boundsMin = 0x20; // f32[3]
    inline constexpr size_t m_boundsMax = 0x2C; // f32[3]
    inline constexpr size_t m_sound = 0x38; // i32
    inline constexpr size_t m_cache = 0x3C; // folded
    inline constexpr size_t m_pad = 0x40;
    inline constexpr size_t m_flags = 0x44; // u32
}

namespace wxl::offsets::layout
{
    struct GadgetRec
    {
        int32_t m_other; // 0x0
    };
    static_assert(sizeof(GadgetRec) == 0x4);
}
