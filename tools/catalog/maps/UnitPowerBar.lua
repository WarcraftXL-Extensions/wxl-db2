-- SPDX-License-Identifier: GPL-3.0-or-later
-- UnitPowerBar: an alternate power bar, its texts, range, insets, textures and colors (vehicle bars). Not required.
return {
    table = "UnitPowerBar",
    layout = 0x9F140C01, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\unitpowerbar.db2",
    fields = {
        { "Name_lang", "name", "string" },
        { "Cost_lang", "cost", "string" },
        { "OutOfError_lang", "outOfError", "string" },
        { "ToolTip_lang", "toolTip", "string" },
        { "MinPower", "minPower", "value" },
        { "MaxPower", "maxPower", "value" },
        { "StartPower", "startPower", "value" },
        { "CenterPower", "centerPower", "value" },
        { "BarType", "barType", "value" },
        { "Flags", "flags", "value" },
        { "StartInset", "startInset", "float" },
        { "EndInset", "endInset", "float" },
        { "FileDataID", "fileDataId", "value", 6 },
        { "Color", "color", "value", 6 },
    },
}
