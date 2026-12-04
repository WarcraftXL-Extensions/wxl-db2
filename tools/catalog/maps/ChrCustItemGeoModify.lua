-- SPDX-License-Identifier: GPL-3.0-or-later
-- ChrCustItemGeoModify: a geoset change a skin makes to its items (schemas/appearance/Recipes.cpp). Not required.
return {
    table = "ChrCustItemGeoModify",
    layout = 0x2986E1F3, -- 12.1.7
    required = false,
    file = "DBFilesClient\\chrcustitemgeomodify.db2",
    fields = {
        { "GeosetType", "geosetType", "value" },
        { "Original", "original", "value" },
        { "Override", "override", "value" },
    },
}
