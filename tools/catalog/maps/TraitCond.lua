-- SPDX-License-Identifier: GPL-3.0-or-later
-- TraitCond: a condition a tree, group, node or entry sets (level, points spent, spec set...). Not required: the talent
-- and spell data built on it is empty without it.
return {
    table = "TraitCond",
    layout = 0xBFDD1994, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    required = false,
    file = "DBFilesClient\\traitcond.db2",
    fields = {
        { "CondType", "condType", "value" },
        { "TraitTreeID", "traitTreeId", "value" },
        { "GrantedRanks", "grantedRanks", "value" },
        { "QuestID", "questId", "value" },
        { "AchievementID", "achievementId", "value" },
        { "SpecSetID", "specSetId", "value" },
        { "TraitNodeGroupID", "traitNodeGroupId", "value" },
        { "TraitNodeID", "traitNodeId", "value" },
        { "TraitNodeEntryID", "traitNodeEntryId", "value" },
        { "TraitCurrencyID", "traitCurrencyId", "value" },
        { "SpentAmountRequired", "spentAmountRequired", "value" },
        { "Flags", "flags", "value" },
        { "RequiredLevel", "requiredLevel", "value" },
        { "FreeSharedStringID", "freeSharedStringId", "value" },
        { "SpendMoreSharedStringID", "spendMoreSharedStringId", "value" },
        { "TraitCondAccountElementID", "traitCondAccountElementId", "value" },
    },
}
