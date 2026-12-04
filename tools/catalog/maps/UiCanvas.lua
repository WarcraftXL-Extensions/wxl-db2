-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiCanvas: the size of a canvas atlas rectangles are given on (interface atlases). Not required: the client's data
-- may lack the file.
return {
    table = "UiCanvas",
    layout = 0x9CA2CFB4, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uicanvas.db2",
    fields = {
        { "Width", "width", "value" },
        { "Height", "height", "value" },
    },
}
