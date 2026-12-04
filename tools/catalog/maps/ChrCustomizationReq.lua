-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationReq: who may take a choice (schemas/appearance: the rules). Not required: without it the recipes
-- build without the rules.
return {
    table = "ChrCustomizationReq",
    layout = 0xCA154412, -- 12.1.7
    required = false,
    file = "DBFilesClient\\chrcustomizationreq.db2",
    fields = {
        { "ReqType", "reqType", "value" },
        { "ClassMask", "classMask", "value" },
        { "ReqAchievementID", "reqAchievementId", "value" },
        { "ReqQuestID", "reqQuestId", "value" },
        { "ReqItemModifiedAppearanceID", "reqItemModifiedAppearanceId", "value" },
        { "RaceMasks", "raceMasks", "value", 2 },
    },
}
