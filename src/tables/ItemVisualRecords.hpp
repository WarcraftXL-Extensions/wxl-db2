// SPDX-License-Identifier: GPL-3.0-or-later
// The client's weapon enchantment visual records (ItemVisualEffects, ItemVisuals, SpellItemEnchantment): the SDK's typed
// views of the records as Wow.exe 12340 holds them in memory (wxl/offsets/<Name>Rec.hpp), and the WowClientDB<T>
// container over them. The SDK asserts the record sizes and offsets; the views type every pointer member void*, TextOf
// and FieldOf (TableTexts.hpp) read and write the text ones.
// The loads check the columns and row sizes (WowClientDB_Common<T>::Load: ItemVisualEffects 2 / 8 at 0x00646460,
// ItemVisuals 6 / 0x18 at 0x006466B0, SpellItemEnchantment 0x26 / 0x98 at 0x0064F8F0). SpellItemEnchantment holds one
// name in memory (the file's 16 locale columns and their flags read into one pointer): 0x58 bytes a record, the file's
// 0x98 a row.

#pragma once

#include "client/Types.hpp"

#include "wxl/offsets/ItemVisualEffectsRec.hpp"
#include "wxl/offsets/ItemVisualsRec.hpp"
#include "wxl/offsets/SpellItemEnchantmentRec.hpp"

#include <cstddef>
#include <cstdint>

namespace wxl_db2::client
{
    using wxl::offsets::layout::ItemVisualEffectsRec;
    using wxl::offsets::layout::ItemVisualsRec;
    using wxl::offsets::layout::SpellItemEnchantmentRec;

#pragma pack(push, 1)
    struct IDatabase_ItemVisual
    {
        void* const* vftable; // 0x000
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes).
    template <class T>
    struct WowClientDB_ItemVisual : WowClientDB_Base, IDatabase_ItemVisual
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(offsetof(WowClientDB_ItemVisual<ItemVisualsRec>, m_records) == 0x1C);
    static_assert(sizeof(WowClientDB_ItemVisual<ItemVisualsRec>) == 0x24);
#pragma pack(pop)
}
