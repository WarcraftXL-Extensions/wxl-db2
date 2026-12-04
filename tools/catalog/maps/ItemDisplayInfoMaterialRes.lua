-- SPDX-License-Identifier: GPL-3.0-or-later
-- ItemDisplayInfoMaterialRes: the body textures of an item display, one per component section, by the file's
-- relationship block. Not required.
return {
    table = "ItemDisplayInfoMaterialRes",
    layout = 0xAA462C0E, -- 12.1.7
    required = false,
    file = "DBFilesClient\\itemdisplayinfomaterialres.db2",
    fields = {
        { "ComponentSection", "componentSection", "value" },
        { "MaterialResourcesID", "materialResourcesId", "value" },
    },
    parent = { column = "ItemDisplayInfoID", table = "ItemDisplayInfo", name = "itemDisplayInfoId" },
}
