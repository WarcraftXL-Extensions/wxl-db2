-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellVisualKitModelAttach: a model a kit attaches and the animations it plays
-- (schemas/spellvisual/SpellVisualKits.cpp, the character creation scene).
return {
    table = "SpellVisualKitModelAttach",
    layout = 0x02CF8554, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "spellvisualkitmodelattach.db2",
    fields = {
        { "Offset", "offset", "float", 3 },
        { "SpellVisualEffectNameID", "spellVisualEffectNameId", "value" },
        { "AttachmentID", "attachmentId", "value" },
        { "PositionerID", "positionerId", "value" },
        { "Yaw", "yaw", "float" },
        { "Pitch", "pitch", "float" },
        { "Roll", "roll", "float" },
        { "Scale", "scale", "float" },
        { "StartDelay", "startDelay", "float" },
        { "StartAnimID", "startAnimId", "value" },
        { "AnimID", "animId", "value" },
        { "EndAnimID", "endAnimId", "value" },
        { "AnimKitID", "animKitId", "value" },
    },
}
