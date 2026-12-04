-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeXTraitCost: a cost of a node, by its node. Not required: the talent and spell data built on it is empty
-- without it.
return {
    table = "TraitNodeXTraitCost",
    layout = 0x4D8C0D05, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodextraitcost.db2",
    fields = {
        { "TraitCostID", "traitCostId", "value" },
    },
    parent = { column = "TraitNodeID", table = "TraitNode", name = "traitNodeId" },
}
