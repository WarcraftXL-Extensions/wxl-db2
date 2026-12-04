-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNode: a node of a talent tree, by its tree. Not required: the talent and spell data built on it is empty without
-- it.
return {
    table = "TraitNode",
    layout = 0xA01A518A, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnode.db2",
    fields = {
        { "PosX", "posX", "value" },
        { "PosY", "posY", "value" },
        { "Type", "type", "value" },
        { "Flags", "flags", "value" },
        { "TraitSubTreeID", "traitSubTreeId", "value" },
    },
    parent = { column = "TraitTreeID", table = "TraitTree", name = "traitTreeId" },
}
