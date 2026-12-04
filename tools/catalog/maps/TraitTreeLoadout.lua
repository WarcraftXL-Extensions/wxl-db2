-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitTreeLoadout: a preset loadout of a tree for a specialization; FindByChrSpecializationID finds a loadout of a
-- specialization. Not required: the talent and spell data built on it is empty without it.
return {
    table = "TraitTreeLoadout",
    layout = 0x963A2972, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traittreeloadout.db2",
    fields = {
        { "TraitTreeID", "traitTreeId", "value" },
        { "ChrSpecializationID", "chrSpecializationId", "value" },
    },
    relations = {
        { column = "ChrSpecializationID", table = "ChrSpecialization" },
    },
}
