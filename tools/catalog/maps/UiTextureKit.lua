-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiTextureKit: the prefix of a texture kit's atlas names (interface atlases, the Lua row proxy). Not required.
return {
    table = "UiTextureKit",
    layout = 0x4740638A, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uitexturekit.db2",
    fields = {
        { "KitPrefix", "kitPrefix", "string" },
    },
}
