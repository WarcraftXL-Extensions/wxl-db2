-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationChoice: a choice of an option (schemas/appearance/Customization.cpp, Choices.cpp, LegacyBytes.cpp).
return {
    table = "ChrCustomizationChoice",
    layout = 0x9559C358, -- 12.1.7
    file = "DBFilesClient\\chrcustomizationchoice.db2",
    fields = {
        { "Name_lang", "name", "string" },
        { "ChrCustomizationReqID", "chrCustomizationReqId", "value" },
        { "ChrCustomizationVisReqID", "chrCustomizationVisReqId", "value" },
        { "OrderIndex", "orderIndex", "value" },
        { "UiOrderIndex", "uiOrderIndex", "value" },
        { "Flags", "flags", "value" },
        { "AddedInPatch", "addedInPatch", "value" },
        { "SoundKitID", "soundKitId", "value" },
        { "SwatchColor", "swatchColor", "value", 2 },
    },
    parent = {
        column = "ChrCustomizationOptionID",
        table = "ChrCustomizationOption",
        name = "chrCustomizationOptionId",
    },
}
