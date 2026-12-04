-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationCondModel: the model a choice swaps in (schemas/appearance/Recipes.cpp). Not required.
return {
    table = "ChrCustomizationCondModel",
    layout = 0x601A4522, -- 12.1.7
    required = false,
    file = "DBFilesClient\\chrcustomizationcondmodel.db2",
    fields = {
        { "CreatureModelDataID", "creatureModelDataId", "value" },
    },
}
