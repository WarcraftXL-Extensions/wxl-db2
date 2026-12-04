-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitTree: a talent tree, by its trait system. Not required: the talent and spell data built on it is empty without
-- it.
-- Field_10_0_0_45697_006 and _007 are unnamed in the .dbd: their exposed names spell the column names.
return {
    table = "TraitTree",
    layout = 0xFBCDBA8F, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traittree.db2",
    fields = {
        { "TitleText_lang", "titleText", "string" },
        { "TraitTreeID", "traitTreeId", "value" },
        { "FirstTraitNodeID", "firstTraitNodeId", "value" },
        { "PlayerConditionID", "playerConditionId", "value" },
        { "Flags", "flags", "value" },
        { "Field_10_0_0_45697_006", "minZoom", "float" },
        { "Field_10_0_0_45697_007", "maxZoom", "float" },
        { "UiTextureKitID", "uiTextureKitId", "value" },
    },
    parent = { column = "TraitSystemID", table = "TraitSystem", name = "traitSystemId" },
}
