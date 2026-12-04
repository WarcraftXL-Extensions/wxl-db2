-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiTextureAtlasElement: an atlas name, which its members draw (interface atlases, the Lua row proxy).
return {
    table = "UiTextureAtlasElement",
    layout = 0x7CCBD18F, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "DBFilesClient\\uitextureatlaselement.db2",
    fields = {
        { "Name", "name", "string" },
    },
}
