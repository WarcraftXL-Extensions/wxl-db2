-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitTreeLoadoutEntry: a node choice of a loadout, by its loadout. Not required: the talent and spell data built on
-- it is empty without it.
return {
    table = "TraitTreeLoadoutEntry",
    layout = 0xF17F8192, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traittreeloadoutentry.db2",
    fields = {
        { "SelectedTraitNodeID", "selectedTraitNodeId", "value" },
        { "SelectedTraitNodeEntryID", "selectedTraitNodeEntryId", "value" },
        { "NumPoints", "numPoints", "value" },
        { "OrderIndex", "orderIndex", "value" },
    },
    parent = { column = "TraitTreeLoadoutID", table = "TraitTreeLoadout", name = "traitTreeLoadoutId" },
}
