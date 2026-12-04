-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationSkinnedModel: a skinned model an element adds (schemas/appearance/Recipes.cpp).
return {
    table = "ChrCustomizationSkinnedModel",
    layout = 0x4C32AA8A, -- 12.1.7
    file = "DBFilesClient\\chrcustomizationskinnedmodel.db2",
    fields = {
        { "CollectionsFileDataID", "collectionsFileDataId", "value" },
        { "GeosetType", "geosetType", "value" },
        { "GeosetID", "geosetId", "value" },
    },
}
