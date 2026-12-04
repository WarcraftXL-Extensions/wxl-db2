-- SPDX-License-Identifier: GPL-3.0-or-later
-- UiModelScene: a model scene of the interface (the Lua row proxy, C_ModelInfo). Not required.
return {
    table = "UiModelScene",
    layout = 0xF48839BD, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\uimodelscene.db2",
    fields = {
        { "UiSystemType", "uiSystemType", "value" },
        { "Flags", "flags", "value" },
        { "Context", "context", "value" },
    },
}
