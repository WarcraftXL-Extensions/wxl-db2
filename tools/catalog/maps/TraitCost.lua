-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitCost: an amount of a trait currency. Not required: the talent and spell data built on it is empty without it.
return {
    table = "TraitCost",
    layout = 0x70C65F17, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitcost.db2",
    fields = {
        { "InternalName", "internalName", "string" },
        { "Amount", "amount", "value" },
        { "TraitCurrencyID", "traitCurrencyId", "value" },
        { "CurveID", "curveId", "value" },
    },
}
