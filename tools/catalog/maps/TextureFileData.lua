-- SPDX-License-Identifier: GPL-3.0-or-later
-- TextureFileData: a material's textures (schemas/fdid/FdidResolver.cpp). The row id is the texture's FileDataID; the
-- rows of one material are its children, one per usage type (0 base, 1 specular, 2 emissive).
return {
    table = "TextureFileData",
    layout = 0xBD7C74C2,
    file = "DBFilesClient\\texturefiledata.db2",
    fields = {
        { "UsageType", "usageType", "value" },
    },
    parent = { column = "MaterialResourcesID", table = "MaterialResources", name = "materialResourcesId" },
}
