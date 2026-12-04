-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitDefinition: what an entry grants: its spell, and the name, text and icon that override the spell's. Not
-- required: the talent and spell data built on it is empty without it.
return {
    table = "TraitDefinition",
    layout = 0x060A9F4C, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitdefinition.db2",
    fields = {
        { "OverrideName_lang", "overrideName", "string" },
        { "OverrideSubtext_lang", "overrideSubtext", "string" },
        { "OverrideDescription_lang", "overrideDescription", "string" },
        { "SpellID", "spellId", "value" },
        { "OverrideIcon", "overrideIcon", "value" },
        { "OverridesSpellID", "overridesSpellId", "value" },
        { "VisibleSpellID", "visibleSpellId", "value" },
    },
}
