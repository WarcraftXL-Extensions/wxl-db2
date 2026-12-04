-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitEdge: an edge from a node (its parent, LeftTraitNodeID) to the node it leads to. Not required: the talent and
-- spell data built on it is empty without it.
return {
    table = "TraitEdge",
    layout = 0x907C9B77, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitedge.db2",
    fields = {
        { "VisualStyle", "visualStyle", "value" },
        { "RightTraitNodeID", "rightTraitNodeId", "value" },
        { "Type", "type", "value" },
    },
    parent = { column = "LeftTraitNodeID", table = "TraitNode", name = "leftTraitNodeId" },
}
