-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeEntryXTraitCond: a condition of a node entry, by its entry. Not required: the talent and spell data built on
-- it is empty without it.
return {
    table = "TraitNodeEntryXTraitCond",
    layout = 0x59B38176, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodeentryxtraitcond.db2",
    fields = {
        { "TraitCondID", "traitCondId", "value" },
    },
    parent = { column = "TraitNodeEntryID", table = "TraitNodeEntry", name = "traitNodeEntryId" },
}
