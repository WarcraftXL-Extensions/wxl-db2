-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellMisc: a spell's attributes, timings, school and icons, by the file's relationship block (its spell). Its id is
-- not inline. Not required: the talent and spell data built on it is empty without it.
return {
    table = "SpellMisc",
    layout = 0x434B3607, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\spellmisc.db2",
    fields = {
        { "Attributes", "attributes", "value", 17 },
        { "DifficultyID", "difficultyId", "value" },
        { "CastingTimeIndex", "castingTimeIndex", "value" },
        { "DurationIndex", "durationIndex", "value" },
        { "PvPDurationIndex", "pvpDurationIndex", "value" },
        { "RangeIndex", "rangeIndex", "value" },
        { "SchoolMask", "schoolMask", "value" },
        { "Speed", "speed", "float" },
        { "LaunchDelay", "launchDelay", "float" },
        { "MinDuration", "minDuration", "float" },
        { "SpellIconFileDataID", "spellIconFileDataId", "value" },
        { "ActiveIconFileDataID", "activeIconFileDataId", "value" },
        { "ContentTuningID", "contentTuningId", "value" },
        { "ShowFutureSpellPlayerConditionID", "showFutureSpellPlayerConditionId", "value" },
        { "SpellVisualScript", "spellVisualScript", "value" },
        { "ActiveSpellVisualScript", "activeSpellVisualScript", "value" },
    },
    parent = { column = "SpellID", table = "Spell", name = "spellId" },
}
