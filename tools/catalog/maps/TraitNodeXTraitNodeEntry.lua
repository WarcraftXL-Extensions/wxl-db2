-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeXTraitNodeEntry: an entry of a node, by its node; FindByTraitNodeEntryID finds the node of an entry. Not
-- required: the talent and spell data built on it is empty without it.
return {
    table = "TraitNodeXTraitNodeEntry",
    layout = 0x802ED455, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodextraitnodeentry.db2",
    fields = {
        { "TraitNodeEntryID", "traitNodeEntryId", "value" },
        { "Index", "index", "value" },
    },
    parent = { column = "TraitNodeID", table = "TraitNode", name = "traitNodeId" },
    relations = {
        { column = "TraitNodeEntryID", table = "TraitNodeEntry" },
    },
}
