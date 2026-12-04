-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrSpecialization: a class specialization, by its class. Not required: the talent and spell data built on it is empty
-- without it.
return {
    table = "ChrSpecialization",
    layout = 0xDAB4CA4B, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\chrspecialization.db2",
    fields = {
        { "Name_lang", "name", "string" },
        { "FemaleName_lang", "femaleName", "string" },
        { "Description_lang", "description", "string" },
        { "OrderIndex", "orderIndex", "value" },
        { "PetTalentType", "petTalentType", "value" },
        { "Role", "role", "value" },
        { "Flags", "flags", "value" },
        { "SpellIconFileID", "spellIconFileId", "value" },
        { "PrimaryStatPriority", "primaryStatPriority", "value" },
        { "AnimReplacements", "animReplacements", "value" },
        { "MasterySpellID", "masterySpellId", "value", 2 },
    },
    parent = { column = "ClassID", table = "ChrClasses", name = "classId" },
}
