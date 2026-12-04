-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeEntryXTraitCost: a cost of a node entry, by its entry. Not required: the talent and spell data built on it
-- is empty without it.
return {
    table = "TraitNodeEntryXTraitCost",
    layout = 0xE87DE277, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodeentryxtraitcost.db2",
    fields = {
        { "TraitCostID", "traitCostId", "value" },
    },
    parent = { column = "TraitNodeEntryID", table = "TraitNodeEntry", name = "traitNodeEntryId" },
}
