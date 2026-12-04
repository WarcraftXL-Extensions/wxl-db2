-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiTextureAtlasElementSliceData: the nine-slice margins of an atlas element, found by the element (interface
-- atlases). Not required.
return {
    table = "UiTextureAtlasElementSliceData",
    layout = 0x32F4C664, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uitextureatlaselementslicedata.db2",
    fields = {
        { "Left", "left", "value" },
        { "Top", "top", "value" },
        { "Right", "right", "value" },
        { "Bottom", "bottom", "value" },
        { "SliceMode", "sliceMode", "value" },
    },
    relations = { { column = "UiTextureAtlasElementID", table = "UiTextureAtlasElement" } },
}
