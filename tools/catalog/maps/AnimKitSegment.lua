-- SPDX-License-Identifier: GPL-3.0-or-later
-- AnimKitSegment: a segment of an animation kit (schemas/spellvisual/SpellVisualKits.cpp: a kit's first animation; the
-- character creation scene: every segment, its conditions, speed and bone sets).
return {
    table = "AnimKitSegment",
    layout = 0xA6C970CA, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "animkitsegment.db2",
    fields = {
        { "OrderIndex", "orderIndex", "value" },
        { "AnimID", "animId", "value" },
        { "AnimStartTime", "animStartTime", "value" },
        { "AnimKitConfigID", "animKitConfigId", "value" },
        { "StartCondition", "startCondition", "value" },
        { "StartConditionParam", "startConditionParam", "value" },
        { "StartConditionDelay", "startConditionDelay", "value" },
        { "EndCondition", "endCondition", "value" },
        { "EndConditionParam", "endConditionParam", "value" },
        { "EndConditionDelay", "endConditionDelay", "value" },
        { "Speed", "speed", "float" },
        { "LoopToSegmentIndex", "loopToSegmentIndex", "value" },
        { "BlendInTimeMs", "blendInTimeMs", "value" },
    },
    parent = { column = "ParentAnimKitID", table = "AnimKit", name = "parentAnimKitId" },
}
