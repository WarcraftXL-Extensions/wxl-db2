-- SPDX-License-Identifier: GPL-3.0-or-later
-- CharacterLoadout: a class's outfit for a purpose and a race mask (the character creation scene and outfit); its items
-- are CharacterLoadoutItem rows.
return {
    table = "CharacterLoadout",
    layout = 0x713CE8BB, -- 12.1.7
    -- Any layout read (one declaration reads layout 0, the other this hash); the hash names the 12.1.7 block.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\characterloadout.db2",
    fields = {
        { "ChrClassID", "chrClassId", "value" },
        { "Purpose", "purpose", "value" },
        { "Racemask", "racemask", "value", 2 },
    },
}
