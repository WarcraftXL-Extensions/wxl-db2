-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitNodeGroup: a group of nodes that share conditions and costs. Not required: the talent and spell data built on it
-- is empty without it.
return {
    table = "TraitNodeGroup",
    layout = 0xECA626BE, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitnodegroup.db2",
    fields = {
        { "TraitTreeID", "traitTreeId", "value" },
        { "Flags", "flags", "value" },
    },
}
