-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitSystem: a trait system: its flags, its change spell, its specialization. Not required: the talent and spell data
-- built on it is empty without it.
return {
    table = "TraitSystem",
    layout = 0xC42D9A70, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitsystem.db2",
    fields = {
        { "Flags", "flags", "value" },
        { "WidgetSetID", "widgetSetId", "value" },
        { "TraitChangeSpell", "traitChangeSpell", "value" },
        { "ItemID", "itemId", "value" },
        { "VariationType", "variationType", "value" },
        { "SpecializationID", "specializationId", "value" },
    },
}
