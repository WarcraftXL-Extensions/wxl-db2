-- SPDX-License-Identifier: GPL-3.0-or-later
-- LiquidObject: the flow a map object's liquid gives its water. Not required: without it the water keeps its type's
-- flow.
return {
    table = "LiquidObject",
    layout = 0xCB0D39E8, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "liquidobject.db2",
    fields = {
        { "FlowDirection", "flowDirection", "float" },
        { "FlowSpeed", "flowSpeed", "float" },
    },
}
