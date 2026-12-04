-- SPDX-License-Identifier: GPL-3.0-or-later
-- CreatureModelData: a creature model: its file, geoset data and scale (schemas/appearance/Recipes.cpp, the character
-- creation scene).
return {
    table = "CreatureModelData",
    layout = 0x0F5449F8, -- 12.1.7
    file = "DBFilesClient\\creaturemodeldata.db2",
    fields = {
        { "FileDataID", "fileDataId", "value" },
        { "CreatureGeosetDataID", "creatureGeosetDataId", "value" },
        { "ModelScale", "modelScale", "float" },
    },
}
