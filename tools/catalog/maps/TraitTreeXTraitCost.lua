-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitTreeXTraitCost: a cost of a tree, by its tree. Not required: the talent and spell data built on it is empty
-- without it.
return {
    table = "TraitTreeXTraitCost",
    layout = 0x19EEFE95, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traittreextraitcost.db2",
    fields = {
        { "TraitCostID", "traitCostId", "value" },
    },
    parent = { column = "TraitTreeID", table = "TraitTree", name = "traitTreeId" },
}
