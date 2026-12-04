-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeGroupXTraitNode: a node of a node group, by its group; FindByTraitNodeID finds a group of a node. Not
-- required: the talent and spell data built on it is empty without it.
return {
    table = "TraitNodeGroupXTraitNode",
    layout = 0xB9288EB8, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodegroupxtraitnode.db2",
    fields = {
        { "TraitNodeID", "traitNodeId", "value" },
        { "Index", "index", "value" },
    },
    parent = { column = "TraitNodeGroupID", table = "TraitNodeGroup", name = "traitNodeGroupId" },
    relations = {
        { column = "TraitNodeID", table = "TraitNode" },
    },
}
