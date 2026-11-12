// SPDX-License-Identifier: GPL-3.0-or-later
// The client's weapon enchantment visual records (ItemVisualEffects, ItemVisuals, SpellItemEnchantment), as Wow.exe
// 12340 holds them in memory. Field order from the recompiled client (WoW/Source/DB/Rec/ItemVisualEffectsRec.h,
// ItemVisualsRec.h, SpellItemEnchantmentRec.h), held to Wow.exe by the columns and row sizes its loads check
// (WowClientDB_Common<T>::Load, `cmp eax, <columns>` at +0x12D and `cmp eax, <row size>` at +0x181: ItemVisualEffects
// 2 / 8 at 0x00646460, ItemVisuals 6 / 0x18 at 0x006466B0, SpellItemEnchantment 0x26 / 0x98 at 0x0064F8F0) and by the
// reads the client makes: VisibleItem_C::GetItemEnchantmentVisualID (0x00759050) the enchantment's visual +0x3C;
// CCharacterComponent::ComponentUtilAddItemVisual (0x004EA8F0) the visual's five effects +0x4..+0x14, each effect's
// model path +0x4 (created by CM2Scene::CreateModel and attached to the weapon's attachment 0..4). SpellItemEnchantment
// holds one name in memory (the file's 16 locale columns and their flags read into one pointer): 0x58 bytes a record,
// the file's 0x98 a row.

#pragma once

#include "gen/Types.gen.hpp"

#include <cstddef>
#include <cstdint>

#pragma pack(push, 1)
namespace wxl_db2::gen
{
    struct ItemVisualEffectsRec
    {
        int32_t m_id; // 0x000
        const char * m_model; // 0x004
    };

    struct ItemVisualsRec
    {
        int32_t m_id; // 0x000
        int32_t m_slot[5]; // 0x004: ItemVisualEffects ids, one per weapon attachment 0..4
    };

    struct SpellItemEnchantmentRec
    {
        int32_t m_id; // 0x000
        int32_t m_charges; // 0x004
        int32_t m_effect[3]; // 0x008
        int32_t m_effectPointsMin[3]; // 0x014
        int32_t m_effectPointsMax[3]; // 0x020
        int32_t m_effectArg[3]; // 0x02C
        const char * m_name; // 0x038
        int32_t m_itemVisual; // 0x03C
        int32_t m_flags; // 0x040
        int32_t m_srcItemID; // 0x044
        int32_t m_conditionID; // 0x048
        int32_t m_requiredSkillID; // 0x04C
        int32_t m_requiredSkillRank; // 0x050
        int32_t m_minLevel; // 0x054
    };

    /// WowClientDB<T> of one of the records above (the layout of every WowClientDB<T>, 0x24 bytes).
    struct IDatabase_ItemVisual
    {
        void* const* vftable; // 0x000
    };

    template <class T>
    struct WowClientDB_ItemVisual : WowClientDB_Base, IDatabase_ItemVisual
    {
        T * m_records; // 0x01C
        T ** m_recordsById; // 0x020
    };

    static_assert(sizeof(ItemVisualEffectsRec) == 0x8);
    static_assert(sizeof(ItemVisualsRec) == 0x18);
    static_assert(sizeof(SpellItemEnchantmentRec) == 0x58);
    static_assert(offsetof(SpellItemEnchantmentRec, m_name) == 0x38);
    static_assert(offsetof(SpellItemEnchantmentRec, m_itemVisual) == 0x3C);
    static_assert(offsetof(WowClientDB_ItemVisual<ItemVisualsRec>, m_records) == 0x1C);
    static_assert(sizeof(WowClientDB_ItemVisual<ItemVisualsRec>) == 0x24);
}
#pragma pack(pop)
