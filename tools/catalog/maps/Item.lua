-- SPDX-License-Identifier: GPL-3.0-or-later
-- Item: an item's class, subclass and slot (the character creation scene: a loadout's ranged weapon; the creation
-- outfit: an item's slot).
return {
    table = "Item",
    layout = 0x9A2A4834, -- 12.1.7
    -- Any layout read (one declaration reads layout 0, the other this hash); the hash names the 12.1.7 block.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\item.db2",
    fields = {
        { "ClassID", "classId", "value" },
        { "SubclassID", "subclassId", "value" },
        { "InventoryType", "inventoryType", "value" },
    },
}
