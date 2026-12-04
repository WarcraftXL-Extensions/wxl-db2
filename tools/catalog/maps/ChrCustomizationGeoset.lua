-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustomizationGeoset: a geoset an element shows (schemas/appearance/Recipes.cpp, Choices.cpp).
return {
    table = "ChrCustomizationGeoset",
    layout = 0xBF55F2FB, -- 12.1.7
    file = "DBFilesClient\\chrcustomizationgeoset.db2",
    fields = {
        { "GeosetType", "geosetType", "value" },
        { "GeosetID", "geosetId", "value" },
    },
}
