-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitTreeXTraitCurrency: a currency of a tree, by its tree. Not required: the talent and spell data built on it is
-- empty without it.
return {
    table = "TraitTreeXTraitCurrency",
    layout = 0xE093CD62, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traittreextraitcurrency.db2",
    fields = {
        { "Index", "index", "value" },
        { "TraitCurrencyID", "traitCurrencyId", "value" },
    },
    parent = { column = "TraitTreeID", table = "TraitTree", name = "traitTreeId" },
}
