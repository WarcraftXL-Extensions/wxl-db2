-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeGroupXTraitCost: a cost of a node group, by its group. Not required: the talent and spell data built on it
-- is empty without it.
return {
    table = "TraitNodeGroupXTraitCost",
    layout = 0xFD4B937C, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodegroupxtraitcost.db2",
    fields = {
        { "TraitCostID", "traitCostId", "value" },
    },
    parent = { column = "TraitNodeGroupID", table = "TraitNodeGroup", name = "traitNodeGroupId" },
}
