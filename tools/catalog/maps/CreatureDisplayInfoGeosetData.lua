-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureDisplayInfoGeosetData: the geosets of a creature display, by the file's relationship block
-- (schemas/appearance/Recipes.cpp).
return {
    table = "CreatureDisplayInfoGeosetData",
    layout = 0x5E539080, -- 12.1.7
    file = "DBFilesClient\\creaturedisplayinfogeosetdata.db2",
    fields = {
        { "GeosetIndex", "geosetIndex", "value" },
        { "GeosetValue", "geosetValue", "value" },
    },
    parent = { column = "CreatureDisplayInfoID", table = "CreatureDisplayInfo", name = "creatureDisplayInfoId" },
}
