// SPDX-License-Identifier: GPL-3.0-or-later
// The client's spell visual records (SpellVisual, SpellVisualKit, SpellVisualEffectName, SpellVisualKitModelAttach):
// the SDK's typed views of the 3.3.5 records (wxl/offsets/<Name>Rec.hpp), and the WowClientDB<T> container over them.
// The SDK asserts the record sizes and offsets; the views type every pointer member void*, TextOf and FieldOf
// (TableTexts.hpp) read and write the text ones.
// The loads check the columns and row sizes of Wow.exe 12340 (WowClientDB_Common<T>::Load: SpellVisual 0x20 / 0x80 at
// 0x006519A0, SpellVisualKit 0x26 / 0x98 at 0x006512A0, SpellVisualEffectName 7 / 0x1C at 0x00651050,
// SpellVisualKitModelAttach 0xA / 0x28 at 0x00651750).

#pragma once

#include "client/Types.hpp"

#include "wxl/offsets/SpellVisualEffectNameRec.hpp"
#include "wxl/offsets/SpellVisualKitModelAttachRec.hpp"
#include "wxl/offsets/SpellVisualKitRec.hpp"
#include "wxl/offsets/SpellVisualRec.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::client
{
    using wxl::offsets::layout::SpellVisualEffectNameRec;
    using wxl::offsets::layout::SpellVisualKitModelAttachRec;
    using wxl::offsets::layout::SpellVisualKitRec;
    using wxl::offsets::layout::SpellVisualRec;

#pragma pack(push, 1)
    struct IDatabase_SpellVisual
    {
        void* const* vftable; // 0x000
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes).
    template <class T>
    struct WowClientDB_SpellVisual : WowClientDB_Base, IDatabase_SpellVisual
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(offsetof(WowClientDB_SpellVisual<SpellVisualRec>, m_records) == 0x1C);
    static_assert(sizeof(WowClientDB_SpellVisual<SpellVisualRec>) == 0x24);
#pragma pack(pop)
}
