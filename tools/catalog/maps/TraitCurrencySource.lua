-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitCurrencySource: a source of a currency's points, by its currency. Not required: the talent and spell data built
-- on it is empty without it.
return {
    table = "TraitCurrencySource",
    layout = 0x4C49B6AA, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitcurrencysource.db2",
    fields = {
        { "Requirement_lang", "requirement", "string" },
        { "Amount", "amount", "value" },
        { "QuestID", "questId", "value" },
        { "AchievementID", "achievementId", "value" },
        { "PlayerLevel", "playerLevel", "value" },
        { "TraitNodeEntryID", "traitNodeEntryId", "value" },
        { "SuperDistrictSetID", "superDistrictSetId", "value" },
        { "OrderIndex", "orderIndex", "value" },
    },
    parent = { column = "TraitCurrencyID", table = "TraitCurrency", name = "traitCurrencyId" },
}
