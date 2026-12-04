-- SPDX-License-Identifier: GPL-3.0-or-later
-- ItemAppearance: an appearance's display type (the slot it is drawn in) and its ItemDisplayInfo row. Not required.
return {
    table = "ItemAppearance",
    layout = 0x481C4281, -- 12.1.7
    required = false,
    file = "DBFilesClient\\itemappearance.db2",
    fields = {
        { "DisplayType", "displayType", "value" },
        { "ItemDisplayInfoID", "itemDisplayInfoId", "value" },
    },
}
