-- SPDX-License-Identifier: GPL-3.0-or-later
-- ModelFileData: a model file's bounds, flags and LOD count (schemas/model/ModelStore.cpp). The row id is the
-- model's FileDataID.
return {
    table = "ModelFileData",
    layout = 0x2AE4E788, -- 12.1.7
    -- Any layout read (the declaration reads layout 0); the hash names the 12.1.7 block these fields match.
    anyLayout = true,
    file = "ModelFileData.db2",
    fields = {
        { "GeoBox", "geoBox", "float", 6 },
        { "Flags", "flags", "value" },
        { "LodCount", "lodCount", "value" },
    },
    parent = { column = "ModelResourcesID", table = "ModelResources", name = "modelResourcesId" },
}
