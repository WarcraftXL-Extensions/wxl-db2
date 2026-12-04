-- SPDX-License-Identifier: GPL-3.0-or-later
-- Spell: a spell's subtext and descriptions. A sparse table (strings inline); its id is not inline. Not required: the
-- talent and spell data built on it is empty without it.
return {
    table = "Spell",
    layout = 0xE3D134FB, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    sparse = true,
    required = false,
    file = "DBFilesClient\\spell.db2",
    fields = {
        { "NameSubtext_lang", "nameSubtext", "sparse_string" },
        { "Description_lang", "description", "sparse_string" },
        { "AuraDescription_lang", "auraDescription", "sparse_string" },
    },
}
