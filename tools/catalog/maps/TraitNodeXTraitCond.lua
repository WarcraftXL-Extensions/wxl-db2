-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeXTraitCond: a condition of a node, by its node. Not required: the talent and spell data built on it is empty
-- without it.
return {
    table = "TraitNodeXTraitCond",
    layout = 0xE2160AA8, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodextraitcond.db2",
    fields = {
        { "TraitCondID", "traitCondId", "value" },
    },
    parent = { column = "TraitNodeID", table = "TraitNode", name = "traitNodeId" },
}
