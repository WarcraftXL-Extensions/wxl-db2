// SPDX-License-Identifier: GPL-3.0-or-later
// The client's weapon enchantment visual tables (ItemVisualEffects, ItemVisuals, SpellItemEnchantment) joined to the
// rows the retail tables make (schemas/itemvisual), when the archives hold them. The retail row wins: an ItemVisuals
// row replaces the client's of its id; an enchantment the client holds takes the retail visual (its other fields, what
// the server's enchantment does and its name, stay the client's); an enchantment only retail holds is added with its
// name and visual alone (a visual a server shows, never an enchantment it applies). The ItemVisualEffects rows are
// made, one per retail model, ids after the client's own.

#pragma once

#include "tables/ItemVisualRecords.hpp"
#include "tables/NativeTable.hpp"

#include <cstdint>

namespace wxl_db2::tables
{
    /// The tables, in the order the client loads them (StaticDBLoadAll: ItemVisualEffects, ItemVisuals, then
    /// SpellItemEnchantment).
    enum class ItemVisualTable : uint8_t
    {
        ItemVisualEffects,
        ItemVisuals,
        SpellItemEnchantment,
        Count,
    };

    /// Whether the retail rows join the client's tables (Db2Settings::RetailItemVisuals) and the most emitters a
    /// visual may hold over its five slots (Db2Settings::ItemVisualMaxEmitters; 0: no limit). Set before the client's
    /// tables load.
    void SetRetailItemVisuals(bool on, uint32_t maxEmitters);

    /// After the client's own load of `table` (`db` its WowClientDB<T>, `stringBytes` its file's string block): the
    /// retail rows joined. The retail tables are read once, on the first of the three loads.
    void JoinItemVisualTable(ItemVisualTable table, void* db, const char* file, int32_t line, uint32_t stringBytes);

    const Report& ItemVisualTableReport(ItemVisualTable table);
    const char* ItemVisualTableName(ItemVisualTable table);

    /// Where the joins' lines go; none by default.
    void SetItemVisualLog(LogFn log);

    /// Forgets the retail rows read (tests: each load reads the files again).
    void ResetItemVisuals();
}
