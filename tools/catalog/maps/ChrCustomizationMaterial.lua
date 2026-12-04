-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationMaterial: a texture an element puts on a texture target (schemas/appearance/Recipes.cpp).
return {
    table = "ChrCustomizationMaterial",
    layout = 0xBE9767E9, -- 12.1.7
    file = "DBFilesClient\\chrcustomizationmaterial.db2",
    fields = {
        { "ChrModelTextureTargetID", "chrModelTextureTargetId", "value" },
        { "MaterialResourcesID", "materialResourcesId", "value" },
    },
}
