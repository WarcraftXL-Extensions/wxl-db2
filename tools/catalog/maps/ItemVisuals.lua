-- SPDX-License-Identifier: GPL-3.0-or-later
-- ItemVisuals: the models of an item visual (schemas/itemvisual/ItemVisuals.cpp).
return {
    table = "ItemVisuals",
    layout = 0x4D7EF22C, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "itemvisuals.db2",
    fields = {
        { "ModelFileID", "modelFileId", "value", 5 },
    },
}
