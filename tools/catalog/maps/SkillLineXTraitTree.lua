-- SPDX-License-Identifier: GPL-3.0-or-later
-- SkillLineXTraitTree: the skill line a tree belongs to, by its skill line; FindByTraitTreeID finds the skill line of a
-- tree. Its id is not inline. Not required: the talent and spell data built on it is empty without it.
return {
    table = "SkillLineXTraitTree",
    layout = 0x853B88D6, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\skilllinextraittree.db2",
    fields = {
        { "TraitTreeID", "traitTreeId", "value" },
        { "Variant", "variant", "value" },
    },
    parent = { column = "SkillLineID", table = "SkillLine", name = "skillLineId" },
    relations = {
        { column = "TraitTreeID", table = "TraitTree" },
    },
}
