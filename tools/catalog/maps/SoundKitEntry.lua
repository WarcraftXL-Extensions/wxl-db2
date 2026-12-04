-- SPDX-License-Identifier: GPL-3.0-or-later
-- SoundKitEntry: a file of a sound kit (schemas/sound/SoundKits.cpp).
return {
    table = "SoundKitEntry",
    layout = 0x8F82FF7D, -- 12.1.7
    -- Any layout of these fields: a map's export rewrites the tables (its layout hash may differ).
    anyLayout = true,
    file = "soundkitentry.db2",
    fields = {
        { "FileDataID", "fileDataId", "value" },
        { "Frequency", "frequency", "value" },
        { "Volume", "volume", "float" },
        { "PlayerConditionID", "playerConditionId", "value" },
    },
    parent = { column = "SoundKitID", table = "SoundKit", name = "soundKitId" },
}
