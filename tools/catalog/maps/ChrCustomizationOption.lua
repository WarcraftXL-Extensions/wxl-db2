-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationOption: a customization option of a ChrModel (schemas/appearance/Customization.cpp, Rules).
return {
    table = "ChrCustomizationOption",
    layout = 0xDCC2A86E, -- 12.1.7
    file = "DBFilesClient\\chrcustomizationoption.db2",
    fields = {
        { "Name_lang", "name", "string" },
        { "SecondaryID", "secondaryId", "value" },
        { "Flags", "flags", "value" },
        { "OrderIndex", "orderIndex", "value" },
        { "ChrCustomizationCategoryID", "chrCustomizationCategoryId", "value" },
        { "OptionType", "optionType", "value" },
        { "BarberShopCostModifier", "barberShopCostModifier", "float" },
        { "ChrCustomizationID", "chrCustomizationId", "value" },
        { "Requirement", "requirement", "value" },
        { "SecondaryOrderIndex", "secondaryOrderIndex", "value" },
        { "AddedInPatch", "addedInPatch", "value" },
    },
    parent = { column = "ChrModelID", table = "ChrModel", name = "chrModelId" },
}
