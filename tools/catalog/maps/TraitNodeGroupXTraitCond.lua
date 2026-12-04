-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeGroupXTraitCond: a condition of a node group, by its group. Not required: the talent and spell data built on
-- it is empty without it.
return {
    table = "TraitNodeGroupXTraitCond",
    layout = 0x3F06B639, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodegroupxtraitcond.db2",
    fields = {
        { "TraitCondID", "traitCondId", "value" },
    },
    parent = { column = "TraitNodeGroupID", table = "TraitNodeGroup", name = "traitNodeGroupId" },
}
