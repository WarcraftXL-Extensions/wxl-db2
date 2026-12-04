-- SPDX-License-Identifier: GPL-3.0-or-later
-- ItemModifiedAppearance: the appearances of an item, one per appearance modifier, as children of the item (its id
-- inline). Not required.
return {
    table = "ItemModifiedAppearance",
    layout = 0x03A6C979, -- 12.1.7
    required = false,
    file = "DBFilesClient\\itemmodifiedappearance.db2",
    fields = {
        { "ItemAppearanceModifierID", "itemAppearanceModifierId", "value" },
        { "ItemAppearanceID", "itemAppearanceId", "value" },
        { "OrderIndex", "orderIndex", "value" },
    },
    parent = { column = "ItemID", table = "Item", name = "itemId" },
}
