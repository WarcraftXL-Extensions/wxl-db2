-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiTextureAtlasMember: a rectangle of an atlas texture, by the element it draws (interface atlases: an element has a
-- standard member and often a "-2x" one).
return {
    table = "UiTextureAtlasMember",
    layout = 0x75E12F73, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "DBFilesClient\\uitextureatlasmember.db2",
    fields = {
        { "CommittedName", "committedName", "string" },
        { "UiTextureAtlasID", "uiTextureAtlasId", "value" },
        { "CommittedLeft", "committedLeft", "value" },
        { "CommittedRight", "committedRight", "value" },
        { "CommittedTop", "committedTop", "value" },
        { "CommittedBottom", "committedBottom", "value" },
        { "OverrideWidth", "overrideWidth", "value" },
        { "OverrideHeight", "overrideHeight", "value" },
        { "CommittedFlags", "committedFlags", "value" },
        { "UiCanvasID", "uiCanvasId", "value" },
    },
    parent = { column = "UiTextureAtlasElementID", table = "UiTextureAtlasElement", name = "uiTextureAtlasElementId" },
}
