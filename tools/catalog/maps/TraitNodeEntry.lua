-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeEntry: a choice a node offers: its definition and its ranks. Not required: the talent and spell data built
-- on it is empty without it.
return {
    table = "TraitNodeEntry",
    layout = 0x733B015D, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodeentry.db2",
    fields = {
        { "TraitDefinitionID", "traitDefinitionId", "value" },
        { "MaxRanks", "maxRanks", "value" },
        { "NodeEntryType", "nodeEntryType", "value" },
        { "TraitSubTreeID", "traitSubTreeId", "value" },
    },
}
