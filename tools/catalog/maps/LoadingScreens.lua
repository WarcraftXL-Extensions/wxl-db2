-- SPDX-License-Identifier: GPL-3.0-or-later
-- LoadingScreens: a map's loading screen, its main image, its logo and its skin. Not required: without it the client
-- shows its own screens. Field_8_1_5_28938_006 to _009 are the floats read as the logo's left, top, right and bottom;
-- the .dbd names them by build only, so their exposed names are those names without underscores.
return {
    table = "LoadingScreens",
    layout = 0xF6E51D7F, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "loadingscreens.db2",
    fields = {
        { "LoadingScreenSkinID", "loadingScreenSkinId", "value" },
        { "MainImageFileDataID", "mainImageFileDataId", "value" },
        { "LogoFileDataID", "logoFileDataId", "value" },
        { "Field_8_1_5_28938_006", "logoLeft", "float" },
        { "Field_8_1_5_28938_007", "logoTop", "float" },
        { "Field_8_1_5_28938_008", "logoRight", "float" },
        { "Field_8_1_5_28938_009", "logoBottom", "float" },
    },
}
