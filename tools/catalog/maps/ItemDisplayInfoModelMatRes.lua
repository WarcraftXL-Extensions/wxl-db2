-- SPDX-License-Identifier: GPL-3.0-or-later
-- ItemDisplayInfoModelMatRes: the textures of an item display's models, by the file's relationship block. Not required.
return {
    table = "ItemDisplayInfoModelMatRes",
    layout = 0x52510D63, -- 12.1.7
    required = false,
    file = "DBFilesClient\\itemdisplayinfomodelmatres.db2",
    fields = {
        { "MaterialResourcesID", "materialResourcesId", "value" },
        { "TextureType", "textureType", "value" },
        { "ModelIndex", "modelIndex", "value" },
    },
    parent = { column = "ItemDisplayInfoID", table = "ItemDisplayInfo", name = "itemDisplayInfoId" },
}
