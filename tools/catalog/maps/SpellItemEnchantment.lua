-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellItemEnchantment: an enchantment's name and item visual (schemas/itemvisual/ItemVisuals.cpp). A sparse table.
return {
    table = "SpellItemEnchantment",
    layout = 0x952B72B2, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    sparse = true,
    file = "spellitemenchantment.db2",
    fields = {
        { "Name_lang", "name", "sparse_string" },
        { "ItemVisual", "itemVisual", "value" },
    },
}
