-- SPDX-License-Identifier: GPL-3.0-or-later
-- ManifestInterfaceData: the folder and name of an interface file, by its file data id (the row id). Not required.
return {
    table = "ManifestInterfaceData",
    layout = 0x618AD009, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\manifestinterfacedata.db2",
    fields = {
        { "FilePath", "filePath", "string" },
        { "FileName", "fileName", "string" },
    },
}
