-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCreateClassAnimTarget: a key of a targeting sequence, by the file's relationship block (the character creation
-- scene).
return {
    table = "ChrCreateClassAnimTarget",
    layout = 0xF3212C48, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\chrcreateclassanimtarget.db2",
    fields = {
        { "TargetPositionX", "targetPositionX", "float" },
        { "TargetPositionY", "targetPositionY", "float" },
        { "TargetPositionZ", "targetPositionZ", "float" },
        { "TimeStamp", "timeStamp", "value" },
        -- Unnamed in the .dbd; the scene reads it as the time the target takes to reach the point.
        { "Field_9_0_1_34972_005", "blendMs", "value" }, -- read as the time the target takes to reach the point (not confirmed)
    },
    parent = {
        column = "ChrCreateClassAnimTargetInfoID",
        table = "ChrCreateClassAnimTargetInfo",
        name = "chrCreateClassAnimTargetInfoId",
    },
}
