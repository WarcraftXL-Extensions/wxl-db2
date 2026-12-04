-- SPDX-License-Identifier: GPL-3.0-or-later
-- CharacterLoadoutItem: an item of a CharacterLoadout, by its relation column (the character creation scene and
-- outfit).
return {
    table = "CharacterLoadoutItem",
    layout = 0x0C7A1862, -- 12.1.7
    -- Any layout read (one declaration reads layout 0, the other this hash); the hash names the 12.1.7 block.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\characterloadoutitem.db2",
    fields = {
        { "ItemID", "itemId", "value" },
    },
    parent = { column = "CharacterLoadoutID", table = "CharacterLoadout", name = "characterLoadoutId" },
}
