-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitCurrency: a currency trees spend (talent points). Not required: the talent and spell data built on it is empty
-- without it.
return {
    table = "TraitCurrency",
    layout = 0xA8B0874B, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitcurrency.db2",
    fields = {
        { "Type", "type", "value" },
        { "CurrencyTypesID", "currencyTypesId", "value" },
        { "Flags", "flags", "value" },
        { "Icon", "icon", "value" },
        { "PlayerDataElementAccountID", "playerDataElementAccountId", "value" },
        { "PlayerDataElementCharacterID", "playerDataElementCharacterId", "value" },
        { "SourcedMax", "sourcedMax", "value" },
    },
}
