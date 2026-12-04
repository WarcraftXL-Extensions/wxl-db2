-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationConversion: the client's appearance bytes to choices (schemas/appearance/Choices.cpp,
-- LegacyBytes.cpp). Not required.
return {
    table = "ChrCustomizationConversion",
    layout = 0x98D50CBD, -- 12.1.7
    required = false,
    file = "DBFilesClient\\chrcustomizationconversion.db2",
    fields = {
        { "ChrRacesID", "chrRacesId", "value" },
        { "Sex", "sex", "value" },
        { "OptionID", "optionId", "value" },
        { "Data", "data", "value" },
        { "DependentOptionID", "dependentOptionId", "value" },
        { "DependentData", "dependentData", "value" },
    },
    parent = {
        column = "ChrCustomizationChoiceID",
        table = "ChrCustomizationChoice",
        name = "chrCustomizationChoiceId",
    },
}
