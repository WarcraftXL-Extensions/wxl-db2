-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiTextureAtlas: an atlas texture, its file and size on its canvas (interface atlases). The 12.1.7 block only: the
-- 11.0.0 to 12.1.5 files have no UiTextureAtlasSetID and are refused.
return {
    table = "UiTextureAtlas",
    layout = 0x91378408, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "DBFilesClient\\uitextureatlas.db2",
    fields = {
        { "FileDataID", "fileDataId", "value" },
        { "AtlasWidth", "atlasWidth", "value" },
        { "AtlasHeight", "atlasHeight", "value" },
        { "UiCanvasID", "uiCanvasId", "value" },
    },
}
