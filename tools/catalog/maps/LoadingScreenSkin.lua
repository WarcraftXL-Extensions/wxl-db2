-- SPDX-License-Identifier: GPL-3.0-or-later
-- LoadingScreenSkin: the ten files of a loading screen's frame. Not required: without it the screen has no frame.
return {
    table = "LoadingScreenSkin",
    layout = 0x7FF1EF86, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "loadingscreenskin.db2",
    fields = {
        { "FileDataID", "fileDataId", "value", 10 },
    },
}
