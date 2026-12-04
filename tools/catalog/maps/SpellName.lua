-- SPDX-License-Identifier: GPL-3.0-or-later
-- SpellName: a spell's name. Its id is not inline. Not required: the talent and spell data built on it is empty without
-- it.
return {
    table = "SpellName",
    layout = 0x782EE721, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\spellname.db2",
    fields = {
        { "Name_lang", "name", "string" },
    },
}
