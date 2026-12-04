-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationCategory: a category of the character customization options, its name, icons and camera (character
-- creation). Not required.
return {
    table = "ChrCustomizationCategory",
    layout = 0x1605B68A, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\chrcustomizationcategory.db2",
    fields = {
        { "CategoryName_lang", "categoryName", "string" },
        { "CustomizeIcon", "customizeIcon", "value" },
        { "CustomizeIconSelected", "customizeIconSelected", "value" },
        { "OrderIndex", "orderIndex", "value" },
        { "CameraZoomLevel", "cameraZoomLevel", "value" },
        { "Flags", "flags", "value" },
        { "SpellShapeshiftFormID", "spellShapeshiftFormId", "value" },
        { "CameraDistanceOffset", "cameraDistanceOffset", "float" },
    },
}
